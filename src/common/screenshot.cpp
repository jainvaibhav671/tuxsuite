#include "screenshot.hpp"
#include <QProcess>
#include <QFile>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusMessage>
#include <QDBusArgument>
#include <QColor>
#include <QImage>
#include <QTimer>
#include <QDir>
#include <QTemporaryFile>
#include <QUrl>
#include <cstdio>
#include <cstdlib>
#include <sys/wait.h>
#include <iostream>

static int tempCounter = 0;

QString Screenshot::nextTempFile() {
    return QString("/tmp/powercli-screenshot-%1.png").arg(tempCounter++);
}

void Screenshot::removeTempFile(const QString& file) {
    if (!file.isEmpty() && file.startsWith("/tmp/powercli-screenshot-")) {
        QFile::remove(file);
    }
}

QString Screenshot::detectDE() {
    QString desktop = qgetenv("XDG_CURRENT_DESKTOP").toLower();
    if (desktop.contains("gnome")) return "gnome";
    if (desktop.contains("kde")) return "kde";
    if (desktop.contains("sway")) return "sway";
    if (desktop.contains("hypr")) return "hyprland";
    return "unknown";
}

bool Screenshot::haveCommand(const QString& cmd) {
    QProcess p;
    p.start("which", {cmd});
    p.waitForFinished(1000);
    return p.exitCode() == 0;
}

static QString portalCallScreenshot(const QString& handle, bool interactive) {
    QString optStr = interactive ? "{'interactive': <true>}" : "{}";
    QString cmd = QString("gdbus call --session "
                          "--dest org.freedesktop.impl.portal.desktop.gnome "
                          "--object-path /org/freedesktop/portal/desktop "
                          "--method org.freedesktop.impl.portal.Screenshot.Screenshot "
                          "%1 '' '' \"%2\"")
                      .arg(handle, optStr);

    FILE* fp = popen(cmd.toUtf8().constData(), "r");
    if (!fp) {
        std::cerr << "[screenshot] popen failed" << std::endl;
        return QString();
    }

    char buf[1024];
    QString output;
    while (fgets(buf, sizeof(buf), fp)) {
        output += QString::fromUtf8(buf);
    }
    int status = pclose(fp);
    output = output.trimmed();

    if (WEXITSTATUS(status) != 0) {
        return QString();
    }

    int parenIdx = output.indexOf("(uint32");
    if (parenIdx < 0) return QString();

    QString respStr = output.mid(parenIdx + 7, 1).trimmed();
    uint response = respStr.toUInt();
    if (response != 0) {
        return QString();
    }

    int uriStart = output.indexOf("uri': <'");
    int uriEnd = output.indexOf("'>", uriStart + 8);
    if (uriStart < 0 || uriEnd < 0) return QString();

    QString uri = output.mid(uriStart + 8, uriEnd - uriStart - 8);
    if (uri.startsWith("file://")) {
        return QUrl(uri).toLocalFile();
    }
    return uri;
}

static QString portalCallPickColor(const QString& handle) {
    QString cmd = QString("gdbus call --session "
                          "--dest org.freedesktop.impl.portal.desktop.gnome "
                          "--object-path /org/freedesktop/portal/desktop "
                          "--method org.freedesktop.impl.portal.Screenshot.PickColor "
                          "%1 '' '' \"{}\"")
                      .arg(handle);

    FILE* fp = popen(cmd.toUtf8().constData(), "r");
    if (!fp) {
        std::cerr << "[pickcolor] popen failed" << std::endl;
        return QString();
    }

    char buf[1024];
    QString output;
    while (fgets(buf, sizeof(buf), fp)) {
        output += QString::fromUtf8(buf);
    }
    int status = pclose(fp);
    output = output.trimmed();

    if (WEXITSTATUS(status) != 0) {
        return QString();
    }

    int parenIdx = output.indexOf("(uint32");
    if (parenIdx < 0) return QString();

    QString respStr = output.mid(parenIdx + 7, 1).trimmed();
    uint response = respStr.toUInt();
    if (response != 0) {
        return QString();
    }

    int colorIdx = output.indexOf("color': <(");
    if (colorIdx < 0) return QString();

    int rStart = colorIdx + 11;
    int rEnd = output.indexOf(",", rStart);
    int gEnd = output.indexOf(",", rEnd + 1);
    int bEnd = output.indexOf(")>", gEnd + 1);

    if (rEnd < 0 || gEnd < 0 || bEnd < 0) return QString();

    double r = output.mid(rStart, rEnd - rStart).trimmed().toDouble();
    double g = output.mid(rEnd + 1, gEnd - rEnd - 1).trimmed().toDouble();
    double b = output.mid(gEnd + 1, bEnd - gEnd - 1).trimmed().toDouble();

    return QColor::fromRgbF(r, g, b).name(QColor::HexRgb);
}

ScreenshotResult Screenshot::tryGrimRegion() {
    if (!haveCommand("grim") || !haveCommand("slurp"))
        return {};

    if (detectDE() == "gnome") return {};

    QProcess slurp;
    slurp.start("slurp", {"-f", "%x %y %w %h"});
    if (!slurp.waitForFinished(-1)) {
        ScreenshotResult r;
        r.cancelled = true;
        return r;
    }
    if (slurp.exitCode() != 0) {
        ScreenshotResult r;
        r.cancelled = true;
        return r;
    }

    QString region = QString::fromUtf8(slurp.readAllStandardOutput()).trimmed();
    if (region.isEmpty()) {
        ScreenshotResult r;
        r.cancelled = true;
        return r;
    }

    QString tmpFile = nextTempFile();
    QProcess grim;
    grim.start("grim", {"-g", region, tmpFile});
    grim.waitForFinished(-1);
    if (grim.exitCode() != 0) return {};

    ScreenshotResult r;
    r.file = tmpFile;
    return r;
}

ScreenshotResult Screenshot::tryGnomeScreenshotRegion() {
    if (!haveCommand("gnome-screenshot")) return {};

    QString tmpFile = nextTempFile();
    QProcess gs;
    gs.start("gnome-screenshot", {"--area", "--file", tmpFile});
    gs.waitForFinished(-1);
    if (gs.exitCode() != 0 && !QFile::exists(tmpFile)) {
        ScreenshotResult r;
        r.cancelled = true;
        return r;
    }
    if (!QFile::exists(tmpFile)) return {};

    ScreenshotResult r;
    r.file = tmpFile;
    return r;
}

ScreenshotResult Screenshot::trySpectacleRegion() {
    if (!haveCommand("spectacle")) return {};

    QString tmpFile = nextTempFile();
    QProcess spec;
    spec.start("spectacle", {"-r", "-b", "-n", "-o", tmpFile});
    spec.waitForFinished(-1);
    if (spec.exitCode() != 0 || !QFile::exists(tmpFile)) return {};

    ScreenshotResult r;
    r.file = tmpFile;
    return r;
}

ScreenshotResult Screenshot::captureFullscreen() {
    QString handle = QString("/org/freedesktop/portal/desktop/screenshot%1").arg(tempCounter++);
    QString uri = portalCallScreenshot(handle, false);
    if (!uri.isEmpty()) {
        QString tmpFile = nextTempFile();
        QFile::copy(uri, tmpFile);
        ScreenshotResult r;
        r.file = tmpFile;
        return r;
    }

    if (haveCommand("grim")) {
        QString tmpFile = nextTempFile();
        QProcess grim;
        grim.start("grim", {tmpFile});
        grim.waitForFinished(-1);
        if (grim.exitCode() == 0 && QFile::exists(tmpFile)) {
            ScreenshotResult r;
            r.file = tmpFile;
            return r;
        }
    }

    return {};
}

ScreenshotResult Screenshot::captureRegion() {
    ScreenshotResult r = tryGrimRegion();
    if (r.ok() || r.cancelled) return r;

    QString handle = QString("/org/freedesktop/portal/desktop/screenshot%1").arg(tempCounter++);
    QString uri = portalCallScreenshot(handle, true);
    if (!uri.isEmpty()) {
        ScreenshotResult r2;
        r2.file = uri.startsWith("/tmp/") ? uri : nextTempFile();
        if (!uri.startsWith("/tmp/")) {
            QFile::copy(uri, r2.file);
        }
        return r2;
    }

    r = tryGnomeScreenshotRegion();
    if (r.ok() || r.cancelled) return r;

    r = trySpectacleRegion();
    if (r.ok() || r.cancelled) return r;

    return {};
}

QString Screenshot::pickColorHex() {
    QString handle = QString("/org/freedesktop/portal/desktop/pickcolor%1").arg(tempCounter++);
    QString hex = portalCallPickColor(handle);
    if (!hex.isEmpty()) return hex.toUpper();

    ScreenshotResult ss = captureFullscreen();
    if (!ss.ok()) {
        return QString();
    }

    QImage img(ss.file);
    removeTempFile(ss.file);
    if (img.isNull()) {
        return QString();
    }

    return QColor(img.pixel(img.width() / 2, img.height() / 2)).name(QColor::HexRgb).toUpper();
}
