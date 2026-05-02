#ifndef SCREENSHOT_HPP
#define SCREENSHOT_HPP

#include <QString>

struct ScreenshotResult {
    QString file;
    int x = 0, y = 0, w = 0, h = 0;
    bool cancelled = false;
    bool ok() const { return !file.isEmpty(); }
};

class Screenshot {
public:
    static ScreenshotResult captureFullscreen();
    static ScreenshotResult captureRegion();
    static QString pickColorHex();
    static void removeTempFile(const QString& file);

private:
    static QString nextTempFile();
    static ScreenshotResult tryGrimRegion();
    static ScreenshotResult tryGnomeScreenshotRegion();
    static ScreenshotResult tryGnomeScreenshotFull();
    static ScreenshotResult tryGnomeShellArea();
    static ScreenshotResult tryGnomeShellFull();
    static ScreenshotResult trySpectacleRegion();
    static ScreenshotResult trySpectacleFull();
    static ScreenshotResult tryPortalRegion();
    static ScreenshotResult tryPortalFull();
    static QString tryPickColorGnomeShell();
    static QString tryPickColorFallback();
    static bool haveCommand(const QString& cmd);
    static QString detectDE();
};

#endif
