#include <QQmlExtensionPlugin>
#include <QQmlEngine>
#include <QJSEngine>

#include "fonthelper.h"
#include "pluginregistration.h"

class ModernRecClockPlugin : public QQmlExtensionPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QQmlExtensionInterface/1.0")
public:
    void registerTypes(const char* uri) override {
        Q_ASSERT(uri == QLatin1String("org.kde.plasma.private.modernreclock"));
        registerModernRecClockTypes(uri);
    }

    void initializeEngine(QQmlEngine* engine, const char* uri) override {
        qDebug() << "[ModernRecClock] ModernRecClockPlugin::initializeEngine uri=" << uri << "engine=" << engine;
        // Pre-fetch the (expensive) system font list in the background so the
        // first config-dialog open doesn't pay the fontconfig enumeration cost.
        FontHelper::prefetch();
    }
};


#include "plugin.moc"