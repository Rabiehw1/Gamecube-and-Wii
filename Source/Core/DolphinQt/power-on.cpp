// Modified 2026-12-21 for real-time opening scenes.
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-19 for early same-window presentation.
// Modified 2026-12-18 to accept Start or A during opening playback.
// Power On v1. The host retains its own window, event queue and renderer.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define POWER_ON_SDL3
#include "power-on.h"
#include "Common/Product.h"
#include "Common/StringUtil.h"
#include "Common/ArcadiaOpening.h"
#include <filesystem>
#include <fstream>
#include <locale>
#include <string>
#include <memory>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <chrono>
#include <vector>
#include <windows.h>
#include <Xinput.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include "ArcadiaRenderer.h"
#ifdef POWER_ON_SDL3
#include <SDL3/SDL.h>
#else
#include <SDL.h>
#endif


#include "../private_tv/session.h"
#include "../private_tv/tv_pad.h"
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;
namespace {
// The packaged film is 120 frames of 720p30 with stereo 48 kHz audio.
constexpr int width = ArcadiaOpening::width, height = ArcadiaOpening::height, rate = 48000;
constexpr size_t pcmSize = rate * 4 * 4;
using Bytes = std::vector<unsigned char>;

// Resolve Media Foundation at runtime so a Windows edition without the media
// components can still launch games. The worker owns both modules and COM.
struct Decoder {
	HMODULE mf = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	HMODULE rw = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	decltype(&MFStartup) startup = mf ? reinterpret_cast<decltype(startup)>(GetProcAddress(mf, "MFStartup")) : nullptr;
	decltype(&MFShutdown) shutdown = mf ? reinterpret_cast<decltype(shutdown)>(GetProcAddress(mf, "MFShutdown")) : nullptr;
	decltype(&MFCreateMediaType) type = mf ? reinterpret_cast<decltype(type)>(GetProcAddress(mf, "MFCreateMediaType")) : nullptr;
	decltype(&MFCreateSourceReaderFromURL) open = rw ? reinterpret_cast<decltype(open)>(GetProcAddress(rw, "MFCreateSourceReaderFromURL")) : nullptr;
	bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
	bool ready = com && startup && shutdown && type && open && SUCCEEDED(startup(MF_VERSION, MFSTARTUP_FULL));

	~Decoder()
	{
		if (ready) shutdown();
		if (com) CoUninitialize();
		if (rw) FreeLibrary(rw);
		if (mf) FreeLibrary(mf);
	}

	bool reader(const fs::path& file, bool video, IMFSourceReader** result)
	{
		ComPtr<IMFMediaType> format;
		DWORD id = video ? MF_SOURCE_READER_FIRST_VIDEO_STREAM : MF_SOURCE_READER_FIRST_AUDIO_STREAM;
		if (!ready || FAILED(open(file.c_str(), nullptr, result)) ||
			FAILED((*result)->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE)) ||
			FAILED((*result)->SetStreamSelection(id, TRUE)) || FAILED(type(&format)) ||
			FAILED(format->SetGUID(MF_MT_MAJOR_TYPE, video ? MFMediaType_Video : MFMediaType_Audio)) ||
			FAILED(format->SetGUID(MF_MT_SUBTYPE, video ? MFVideoFormat_NV12 : MFAudioFormat_PCM)) ||
			FAILED((*result)->SetCurrentMediaType(id, nullptr, format.Get())))
			return false;
		return compatible(*result, id);
	}

	static bool compatible(IMFSourceReader* reader, DWORD id)
	{
		ComPtr<IMFMediaType> actual;
		const bool video = id == DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
		GUID subtype{};
		if (FAILED(reader->GetCurrentMediaType(id, &actual)) ||
			FAILED(actual->GetGUID(MF_MT_SUBTYPE, &subtype)) ||
			subtype != (video ? MFVideoFormat_NV12 : MFAudioFormat_PCM))
			return false;
		UINT32 a, b, c;
		if (video) {
			UINT64 dimensions;
			return SUCCEEDED(actual->GetUINT64(MF_MT_FRAME_SIZE, &dimensions)) &&
				dimensions == (UINT64(width) << 32 | height) &&
				(FAILED(actual->GetUINT32(MF_MT_DEFAULT_STRIDE, &a)) || a == width);
		}
		return SUCCEEDED(actual->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &a)) && a == 2 &&
			SUCCEEDED(actual->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &b)) && b == rate &&
			SUCCEEDED(actual->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &c)) && c == 16;
	}
};

bool sample(IMFSourceReader* reader, DWORD id, Bytes& out, bool& end)
{
	ComPtr<IMFSample> data;
	ComPtr<IMFMediaBuffer> buffer;
	DWORD flags = 0;
	if (FAILED(reader->ReadSample(id, 0, nullptr, &flags, nullptr, &data)) ||
		(flags & MF_SOURCE_READERF_ERROR) ||
		((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) && !Decoder::compatible(reader, id)))
		return false;
	end = (flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0;
	if (!data) return true;
	BYTE* raw = nullptr;
	DWORD bytes = 0;
	if (FAILED(data->ConvertToContiguousBuffer(&buffer)) ||
		FAILED(buffer->Lock(&raw, nullptr, &bytes))) return false;
	const bool valid = bytes <= width * height * 3 / 2;
	if (valid) out.insert(out.end(), raw, raw + bytes);
	buffer->Unlock();
	return valid;
}


struct Audio {
    tv5::movie_audio movie;
#ifdef POWER_ON_SDL3
    SDL_AudioStream *device = nullptr;
    bool initialized = false;
    ~Audio() {
        if (device) SDL_DestroyAudioStream(device);
        if (initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    bool start(const Bytes &pcm, int volume) {
        if (volume <= 0) return true;
        if (!initialized) initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
        if (!initialized) return false;
        SDL_AudioSpec spec{};
        spec.freq = rate;
        spec.format = SDL_AUDIO_S16LE;
        spec.channels = 2;
        if (tv5::enabled()) return movie.start(pcm.data(),pcm.size(),volume);
        device = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        return device && SDL_SetAudioStreamGain(device, (std::min)(volume,100) / 100.f) &&
            SDL_PutAudioStreamData(device, pcm.data(), int(pcm.size())) && SDL_ResumeAudioStreamDevice(device);
    }
    bool queued() const { return tv5::enabled() ? movie.queued() : device && SDL_GetAudioStreamQueued(device) > 0; }
#else
    bool queued() const { return device && SDL_GetQueuedAudioSize(device); }

	SDL_AudioDeviceID device = 0;
	~Audio() { close(); }
	void close() {
		if (device) {
			SDL_ClearQueuedAudio(device);
			SDL_CloseAudioDevice(device);
			device = 0;
		}
	}
	bool start(const Bytes &pcm, int volume) {
		if (volume <= 0) return true;
		SDL_AudioSpec spec{};
		spec.freq = rate;
		spec.format = AUDIO_S16LSB;
		spec.channels = 2;
		spec.samples = 512;
		device = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
		if (!device) return false;
		Bytes scaled(pcm.size());
		SDL_MixAudioFormat(scaled.data(), pcm.data(), spec.format, Uint32(pcm.size()),
						   std::min(volume, 100) * SDL_MIX_MAXVOLUME / 100);
		if (SDL_QueueAudio(device, scaled.data(), Uint32(scaled.size())) < 0) return false;
		SDL_PauseAudioDevice(device, 0);
		return true;
	}

#endif
};

struct Stream {
    std::mutex mutex;
    std::condition_variable space;
    std::atomic<bool> cancel{false}, failed{false};
    Bytes audio;
    std::deque<Bytes> frames;
    unsigned next = 0, serial = 0;
    std::thread worker;
    std::unique_ptr<Audio> sound;
    Bytes pixels;
    uint64_t entered = 0, start = 0, neutral = 0;
    bool armed = false, ending = false, finished = false;
    std::jthread early;
    ~Stream() {
        if (early.joinable()) {
            early.request_stop();
            early.join();
        }
        { std::lock_guard<std::mutex> lock(mutex); cancel = true; }
        space.notify_one();
        if (worker.joinable()) worker.join();
    }
	std::atomic<unsigned> lengthMs{4000};
	bool decode(const fs::path& file)
	{
		Decoder decoder;
		ComPtr<IMFSourceReader> audioReader, video;
		if (!decoder.reader(file, false, &audioReader))
			return false;
		bool end = false;
		while (!end && !cancel && audio.size() < pcmSize)
			if (!sample(audioReader.Get(), MF_SOURCE_READER_FIRST_AUDIO_STREAM, audio, end))
				return false;
		if (audio.size() < pcmSize) return false;
		audio.resize(pcmSize);
		audioReader.Reset();
		end = false;
		// Preload the second soundtrack before publishing any frames. Keep
		// one audio clock and the same bounded video queue across the cut.
		const auto opening = file.parent_path() / "openings" / (Common::Product::IsWii() ? "broadway.mp4" : "gekko.mp4");
		std::error_code ec;
		ComPtr<IMFSourceReader> second;
		int limit = 120;
		if (fs::is_regular_file(opening, ec) && decoder.reader(opening, false, &audioReader)) {
			constexpr size_t total = rate * 4 * 9;
			while (!end && !cancel && audio.size() < total)
				if (!sample(audioReader.Get(), MF_SOURCE_READER_FIRST_AUDIO_STREAM, audio, end))
					break;
			if (audio.size() >= total) {
				limit = 270;
				lengthMs = 9000;
			}
			audio.resize(limit == 270 ? total : pcmSize);
			audioReader.Reset();
		}
		arcadia_intro::Renderer renderer;
		const bool live = !cancel && renderer.start(file, arcadia_intro::PowerOn,
			limit == 270 ? (Common::Product::IsWii() ? &arcadia_intro::Broadway : &arcadia_intro::Gekko) : nullptr, width, height);
		if (!live && !cancel) {
			if (!decoder.reader(file, true, &video)) return false;
			if (limit == 270 && !decoder.reader(opening, true, &second)) {
				limit = 120;
				lengthMs = 4000;
				audio.resize(pcmSize);
			}
		}
		end = false;
		for (int count = 0; count < limit && !cancel;) {
			Bytes frame;
			if (live) {
				frame.resize(width * height * 4);
				if (!renderer.draw(count, frame.data())) return false;
			} else {
				if (count == 120 && second.Get()) {
					video = std::move(second);
					end = false;
				}
				if (end) return false;
				if (!sample(video.Get(), MF_SOURCE_READER_FIRST_VIDEO_STREAM, frame, end))
					return false;
				if (frame.empty()) continue;
				if (frame.size() != width * height * 3 / 2) return false;
			}
			std::unique_lock<std::mutex> lock(mutex);
			space.wait(lock, [this] { return cancel || frames.size() < 5; });
			if (cancel) return true;
			frames.push_back(std::move(frame));
			++count;
		}
		return true;
	}
};


// Only the presentation thread owns the stream. The other emulator threads
// observe the gate, never the decoder, SDL device or frame buffer.
using ArcadiaOpening::active;
std::unique_ptr<Stream> movie;
fs::path logFile;
HWND cover = nullptr;

void trace(const char *key) {
    if (!logFile.empty()) {
        std::ofstream log(logFile, std::ios::app);
        log.imbue(std::locale::classic());
        log << GetTickCount64() << " " << key << " " << GetCurrentProcessId() << "\n";
    }
}

// No second HWND or swap chain. The native surface exists before the game renderer.
// Use top-down RGBA masks so the exact same frame can seed the first GPU upload.
void paintEarly(HWND window, const Bytes& pixels) {
    RECT r{};
    if (!GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0) return;
    const int w = (std::min)(int(r.right), int(r.bottom) * width / height);
    const int h = w * height / width;
    HDC dc = GetDC(window);
    if (!dc) return;
    BITMAPV4HEADER info{};
    info.bV4Size = sizeof(info);
    info.bV4Width = width;
    info.bV4Height = -height;
    info.bV4Planes = 1;
    info.bV4BitCount = 32;
    info.bV4V4Compression = BI_BITFIELDS;
    info.bV4RedMask = 0x0000ff;
    info.bV4GreenMask = 0x00ff00;
    info.bV4BlueMask = 0xff0000;
    const int x = (r.right - w) / 2, y = (r.bottom - h) / 2;
    if (x) {
        PatBlt(dc, 0, 0, x, r.bottom, BLACKNESS);
        PatBlt(dc, x + w, 0, r.right - x - w, r.bottom, BLACKNESS);
    }
    if (y) {
        PatBlt(dc, 0, 0, r.right, y, BLACKNESS);
        PatBlt(dc, 0, y + h, r.right, r.bottom - y - h, BLACKNESS);
    }
    StretchDIBits(dc, x, y, w, h, 0, 0, width, height, pixels.data(),
                  reinterpret_cast<const BITMAPINFO*>(&info), DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(window, dc);
}

bool tick(Stream &m, int volume, HWND window = nullptr) {
    const auto now = GetTickCount64();
    if (!m.entered) m.entered = now;
    if (m.failed || (!m.start && now - m.entered > 4000)) {
        trace("decoder-failed");
        return false;
    }
    DWORD foreground = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    bool skip = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
    bool held = skip || ((GetAsyncKeyState(VK_RETURN) | GetAsyncKeyState(VK_SPACE)) & 0x8000);
    if (tv5::enabled()) {
        skip = held = false;
        int count = 0;
        auto ids = SDL_GetGamepads(&count);
        for (int i=0;ids && i<count;++i) {
            if (!tv_pad::allow(ids[i])) continue;
            if (auto *pad=SDL_OpenGamepad(ids[i])) {
                skip = held = SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_START) ||
                              SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_SOUTH);
                SDL_CloseGamepad(pad);
            }
        }
        SDL_free(ids);
    } else for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
        XINPUT_STATE input{};
        if (XInputGetState(i, &input) != ERROR_SUCCESS) continue;
        skip |= (input.Gamepad.wButtons & (XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_A)) != 0;
        held |= input.Gamepad.wButtons != 0;
    }
    if (held) m.neutral = 0;
    else if (!m.neutral) m.neutral = now;
    if (!skip) m.armed = true;
    const bool requested = m.armed && skip && (tv5::enabled() || foreground == GetCurrentProcessId());
    const unsigned duration = m.lengthMs.load();
    const auto elapsed = m.start ? now - m.start : 0;
    if (!m.ending && (requested || (elapsed >= duration &&
            (elapsed >= duration + 250 || !m.sound || !m.sound->queued())))) {
        trace(requested ? "skip-pressed" : "film-ended");
        m.sound.reset();
        trace("audio-closed");
        m.ending = true;
    }
    if (m.ending) {
        if (!m.neutral || now - m.neutral < 50) return true;
        trace("controls-released");
        return false;
    }
    if (!m.start && cover && IsWindowVisible(cover) && now - m.entered < 2000)
        return true;
    Bytes frame;
    {
        std::lock_guard<std::mutex> lock(m.mutex);
        if (!m.start && m.frames.size() < 2) return true;
        while (m.next <= unsigned(elapsed * 30 / 1000) && !m.frames.empty()) {
            frame = std::move(m.frames.front());
            m.frames.pop_front();
            ++m.next;
        }
    }
    if (frame.empty()) return true;
    m.space.notify_one();
    if (frame.size() == width * height * 4) {
        m.pixels.swap(frame);
    } else {
        m.pixels.resize(width * height * 4);
        const auto converted = SDL_ConvertPixels(width, height, SDL_PIXELFORMAT_NV12, frame.data(), width,
                                                SDL_PIXELFORMAT_RGBA32, m.pixels.data(), width * 4);
#ifdef POWER_ON_SDL3
        if (!converted) return false;
#else
        if (converted < 0) return false;
#endif
    }
    {
        std::lock_guard lock(ArcadiaOpening::frame_mutex);
        if (window && ArcadiaOpening::native_presentation)
            paintEarly(window, m.pixels);
        ArcadiaOpening::pending.swap(m.pixels);
        ArcadiaOpening::available = true;
    }
    ++m.serial;
    if (!m.start) {
        if (!m.sound) m.sound = std::make_unique<Audio>();
        if (!m.sound->start(m.audio, volume)) trace("audio-unavailable");
        m.start = GetTickCount64();
        trace("film-start");
    }
    return true;
}
} // namespace

void power_on_args(int *argc, char **argv) {
    for (int i = 1; i + 1 < *argc; ++i)
        if (!std::strcmp(argv[i], "-u"))
            logFile = fs::path(UTF8ToWString(argv[i+1])) / ".." / "logs" / "startup.log";
    for (int i = 1; i + 2 < *argc; ++i) {
        if (std::strcmp(argv[i], "--arcadia-startup-v1")) continue;
        const auto path = fs::path(UTF8ToWString(argv[i+1]));
        cover = reinterpret_cast<HWND>(std::strtoull(argv[i+2], nullptr, 10));
        *argc -= 3;
        for (int j = i; j < *argc; ++j) argv[j] = argv[j+3];
        argv[*argc] = nullptr;
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) return;
        try {
            movie = std::make_unique<Stream>();
            movie->worker = std::thread([m = movie.get(), path] {
                try { m->failed = !m->decode(path); }
                catch (...) { m->failed = true; }
            });
            ArcadiaOpening::ready = false;
            active = true;
            trace("boot-start");
        } catch (...) { movie.reset(); }
        return;
    }
}

int power_on_active() { return active.load(); }
void power_on_begin_window(void* window, int volume) {
    if (!active || !window || !movie || movie->early.joinable()) return;
    try {
        // Initialize audio on the host before controller enumeration starts SDL.
        movie->sound = std::make_unique<Audio>();
        if (volume > 0) movie->sound->initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
        ArcadiaOpening::native_presentation = true;
        movie->early = std::jthread([m = movie.get(), window, volume](std::stop_token stop) {
            try {
                while (!stop.stop_requested() && ArcadiaOpening::native_presentation) {
                    if (!tick(*m, volume, static_cast<HWND>(window))) {
                        m->finished = true;
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(4));
                }
            } catch (...) { m->failed = true; }
            ArcadiaOpening::native_presentation = false;
        });
    } catch (...) { ArcadiaOpening::native_presentation = false; }
}

int power_on_acquire() {
    if (ArcadiaOpening::native_presentation) return 0;
    if (movie && movie->early.joinable()) movie->early.join();
    return 1;
}

void power_on_cancel() {
    ArcadiaOpening::native_presentation = false;
    if (movie && movie->early.joinable()) {
        movie->early.request_stop();
        movie->early.join();
    }
    active = false;
    movie.reset();
    std::lock_guard lock(ArcadiaOpening::frame_mutex);
    ArcadiaOpening::available = false;
    Bytes{}.swap(ArcadiaOpening::pending);
}
int power_on_tick(int volume) {
    if (!active) return 0;
    try {
        if (!movie->finished && tick(*movie, volume)) return 1;
    } catch (...) { trace("presentation-failed"); }
    power_on_cancel();
    trace("game-ready");
    return 0;
}
unsigned power_on_serial() { return movie ? movie->serial : 0; }
