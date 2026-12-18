// Copyright 2025 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#include "Common/DirectIOFile.h"

#include <utility>

#include <windows.h>

#include <cstring>

#include "Common/Buffer.h"
#include "Common/CommonFuncs.h"
#include "Common/MathUtil.h"
#include "Common/StringUtil.h"

#include "Common/Assert.h"

namespace File
{
DirectIOFile::DirectIOFile() = default;

DirectIOFile::~DirectIOFile()
{
  Close();
}

DirectIOFile::DirectIOFile(const DirectIOFile& other)
{
  *this = other.Duplicate();
}

DirectIOFile& DirectIOFile::operator=(const DirectIOFile& other)
{
  return *this = other.Duplicate();
}

DirectIOFile::DirectIOFile(DirectIOFile&& other)
{
  Swap(other);
}

DirectIOFile& DirectIOFile::operator=(DirectIOFile&& other)
{
  Close();
  Swap(other);
  return *this;
}

DirectIOFile::DirectIOFile(const std::string& path, AccessMode access_mode, OpenMode open_mode)
{
  Open(path, access_mode, open_mode);
}

bool DirectIOFile::Open(const std::string& path, AccessMode access_mode, OpenMode open_mode)
{
  ASSERT(!IsOpen());

  if (open_mode == OpenMode::Default)
    open_mode = (access_mode == AccessMode::Write) ? OpenMode::Truncate : OpenMode::Existing;

  // This is not a sensible combination. Fail here to not rely on OS-specific behaviors.
  if (access_mode == AccessMode::Read && open_mode == OpenMode::Truncate)
    return false;

  DWORD desired_access = GENERIC_READ | GENERIC_WRITE;
  if (access_mode == AccessMode::Read)
    desired_access = GENERIC_READ;
  else if (access_mode == AccessMode::Write)
    desired_access = GENERIC_WRITE;

  if (access_mode != AccessMode::Read)
  {
    // Allow deleting and renaming through our handle.
    desired_access |= DELETE;
  }

  // All sharing is allowed to more closely match default behavior on other OSes.
  constexpr DWORD share_mode = FILE_SHARE_DELETE | FILE_SHARE_READ | FILE_SHARE_WRITE;

  DWORD creation_disposition = OPEN_ALWAYS;
  if (open_mode == OpenMode::Truncate)
    creation_disposition = CREATE_ALWAYS;
  else if (open_mode == OpenMode::Create)
    creation_disposition = CREATE_NEW;
  else if (open_mode == OpenMode::Existing)
    creation_disposition = OPEN_EXISTING;

  m_handle = CreateFile(UTF8ToTStr(path).c_str(), desired_access, share_mode, nullptr,
                        creation_disposition, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (!IsOpen())
    WARN_LOG_FMT(COMMON, "CreateFile: {}", Common::GetLastErrorString());

  return IsOpen();
}

bool DirectIOFile::Close()
{
  if (!IsOpen())
    return false;

  m_current_offset = 0;

  return CloseHandle(std::exchange(m_handle, INVALID_HANDLE_VALUE)) != 0;
}

bool DirectIOFile::IsOpen() const
{
  return m_handle != INVALID_HANDLE_VALUE;
}

template <auto* TransferFunc>
static bool OverlappedTransfer(HANDLE handle, u64 offset, auto* data_ptr, u64 size)
{
  // ReadFile/WriteFile take a 32bit size so we must loop to handle our 64bit size.
  while (true)
  {
    OVERLAPPED overlapped{};
    overlapped.Offset = DWORD(offset);
    overlapped.OffsetHigh = DWORD(offset >> 32);

    DWORD bytes_transferred{};
    if (TransferFunc(handle, data_ptr, MathUtil::SaturatingCast<DWORD>(size), &bytes_transferred,
                     &overlapped) == 0)
    {
      ERROR_LOG_FMT(COMMON, "OverlappedTransfer: {}", Common::GetLastErrorString());
      return false;
    }

    size -= bytes_transferred;

    if (size == 0)
      return true;

    offset += bytes_transferred;
    data_ptr += bytes_transferred;
  }
}

bool DirectIOFile::OffsetRead(u64 offset, u8* out_ptr, u64 size)
{
  return OverlappedTransfer<ReadFile>(m_handle, offset, out_ptr, size);
}

bool DirectIOFile::OffsetWrite(u64 offset, const u8* in_ptr, u64 size)
{
  return OverlappedTransfer<WriteFile>(m_handle, offset, in_ptr, size);
}

u64 DirectIOFile::GetSize() const
{
  LARGE_INTEGER result{};
  if (GetFileSizeEx(m_handle, &result) != 0)
    return result.QuadPart;

  return 0;
}

bool DirectIOFile::Seek(s64 offset, SeekOrigin origin)
{
  if (!IsOpen())
    return false;

  u64 reference_pos = 0;
  switch (origin)
  {
  case SeekOrigin::Current:
    reference_pos = m_current_offset;
    break;
  case SeekOrigin::End:
    reference_pos = GetSize();
    break;
  default:
    break;
  }

  // Don't let our current offset underflow.
  if (offset < 0 && u64(-offset) > reference_pos)
    return false;

  m_current_offset = reference_pos + offset;
  return true;
}

bool DirectIOFile::Flush()
{
  return FlushFileBuffers(m_handle) != 0;
}

void DirectIOFile::Swap(DirectIOFile& other)
{
  std::swap(m_handle, other.m_handle);
  std::swap(m_current_offset, other.m_current_offset);
}

DirectIOFile DirectIOFile::Duplicate() const
{
  DirectIOFile result;

  if (!IsOpen())
    return result;

  const auto current_process = GetCurrentProcess();
  if (DuplicateHandle(current_process, m_handle, current_process, &result.m_handle, 0, FALSE,
                      DUPLICATE_SAME_ACCESS) == 0)
  {
    ERROR_LOG_FMT(COMMON, "DuplicateHandle: {}", Common::GetLastErrorString());
  }

  ASSERT(result.IsOpen());

  result.m_current_offset = m_current_offset;

  return result;
}

bool Resize(DirectIOFile& file, u64 size)
{
  // This operation is not "atomic", but it's the only thing we're using the file pointer for.
  // Concurrent `Resize` would need some external synchronization to prevent race regardless.
  const LARGE_INTEGER distance{.QuadPart = LONGLONG(size)};
  return (SetFilePointerEx(file.GetHandle(), distance, nullptr, FILE_BEGIN) != 0) &&
         (SetEndOfFile(file.GetHandle()) != 0);
}

bool Rename(DirectIOFile& file, const std::string& source_path [[maybe_unused]],
            const std::string& destination_path)
{
  const auto dest_name = UTF8ToWString(destination_path);
  const auto dest_name_byte_size = DWORD(dest_name.size() * sizeof(WCHAR));
  FILE_RENAME_INFO info{
      .ReplaceIfExists = TRUE,
      .FileNameLength = dest_name_byte_size,  // The size in bytes, not including null termination.
  };
  constexpr auto filename_struct_offset = offsetof(FILE_RENAME_INFO, FileName);
  Common::UniqueBuffer<u8> buffer(filename_struct_offset + dest_name_byte_size + sizeof(WCHAR));
  std::memcpy(buffer.data(), &info, filename_struct_offset);
  std::memcpy(buffer.data() + filename_struct_offset, dest_name.c_str(),
              dest_name_byte_size + sizeof(WCHAR));
  return SetFileInformationByHandle(file.GetHandle(), FileRenameInfo, buffer.data(),
                                    DWORD(buffer.size())) != 0;
}

bool Delete(DirectIOFile& file, const std::string& filename)
{
  FILE_DISPOSITION_INFO info{.DeleteFile = TRUE};
  return SetFileInformationByHandle(file.GetHandle(), FileDispositionInfo, &info, sizeof(info)) !=
         0;
}

}  // namespace File
