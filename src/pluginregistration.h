#pragma once

#include <QQmlEngine>
#include <QJSEngine>

#include "clockmodel.h"
#include "fonthelper.h"
#include "logger.h"
#include "thememanager.h"
#include "timezonehelper.h"
#include "wallpaperhelper.h"

// Registers the backend types under the given URI. Shared by the QML plugin and
// the tests so both exercise the same registration.
inline void registerModernRecClockTypes(const char *uri)
{
    qmlRegisterSingletonType<TimeZoneHelper>(uri, 1, 0, "TimeZone",
        [](QQmlEngine*, QJSEngine*) -> QObject* {
            return new TimeZoneHelper();
        });
    qmlRegisterSingletonType<WallpaperHelper>(uri, 1, 0, "Wallpaper",
        [](QQmlEngine*, QJSEngine*) -> QObject* {
            return new WallpaperHelper();
        });
    qmlRegisterSingletonType<Logger>(uri, 1, 0, "Log",
        [](QQmlEngine*, QJSEngine*) -> QObject* {
            Logger *logger = Logger::instance();
            // Process-wide logger: without this the engine deletes it when the
            // config dialog closes, and the next open resolves freed memory.
            QQmlEngine::setObjectOwnership(logger, QQmlEngine::CppOwnership);
            return logger;
        });
    qmlRegisterSingletonType<ThemeManager>(uri, 1, 0, "ThemeManager",
        [](QQmlEngine*, QJSEngine*) -> QObject* {
            return new ThemeManager();
        });
    qmlRegisterSingletonType<FontHelper>(uri, 1, 0, "Fonts",
        [](QQmlEngine*, QJSEngine*) -> QObject* {
            return new FontHelper();
        });
    qmlRegisterType<ClockModel>(uri, 1, 0, "ClockModel");
}
