// SPDX-License-Identifier: MIT
#pragma once
#include <QVariant>
#include <QTimer>
#include <QWidget>
#include "session.h"
namespace tv5 {
inline void show(QWidget *w) {
    if (!w->property("privateTV").toBool()) {
        w->setProperty("privateTV", true);
        w->setAttribute(Qt::WA_ShowWithoutActivating);
        w->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        auto *timer=new QTimer(w);
        QObject::connect(timer,&QTimer::timeout,w,[w] {
            if (w->isVisible() && !fit(reinterpret_cast<HWND>(w->winId()))) w->close();
        });
        timer->start(150);
    }
    w->show();
    if (!fit(reinterpret_cast<HWND>(w->winId()))) w->close();
}
}
