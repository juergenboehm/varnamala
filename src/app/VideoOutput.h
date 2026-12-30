#pragma once

#include <QGuiApplication>

inline void configureVideoOutput(const QString &platform = QGuiApplication::platformName())
{
    if (platform != QStringLiteral("xcb"))
        return;

    // vavp8dec lieferte beim Vor- und Zurücksetzen im pausierten WebM grüne
    // Bilder. libvpx bevorzugen, vorhandene VP8-Vorgaben aber beibehalten.
    auto ranks = qgetenv("GST_PLUGIN_FEATURE_RANK");
    if (!ranks.toLower().contains("vp8")) {
        if (!ranks.isEmpty())
            ranks += ',';
        qputenv("GST_PLUGIN_FEATURE_RANK", ranks + "vp8dec:512");
    }

    // Qt 5 prüft beide Ausgaben schon beim Erzeugen des Players. Die automatische
    // Suche kann dabei im VA-API-Treiber abstürzen.
    if (qEnvironmentVariableIsEmpty("QT_GSTREAMER_WINDOW_VIDEOSINK"))
        qputenv("QT_GSTREAMER_WINDOW_VIDEOSINK", "glimagesink");

    // Qt 5.15 wählt QVideoWindowControl, wenn es für das zusätzliche
    // GStreamer-Widget keine Sink-Factory gibt. "none" hält diesen Weg frei
    // und vermeidet WA_PaintOnScreen am internen QWidget.
    if (qEnvironmentVariableIsEmpty("QT_GSTREAMER_WIDGET_VIDEOSINK"))
        qputenv("QT_GSTREAMER_WIDGET_VIDEOSINK", "none");

    // EGL benötigt auf gemischten Intel/NVIDIA-Systemen keine NV-GLX-Erweiterung.
    if (qEnvironmentVariableIsEmpty("GST_GL_PLATFORM"))
        qputenv("GST_GL_PLATFORM", "egl");
}
