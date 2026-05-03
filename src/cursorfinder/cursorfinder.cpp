#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QDBusInterface>
#include <cmath>
#include <iostream>

#ifdef Q_OS_LINUX
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <dlfcn.h>
#endif

static QPoint getCursorPosX11() {
#ifdef Q_OS_LINUX
    void* xlib = dlopen("libX11.so.6", RTLD_LAZY);
    if (!xlib) xlib = dlopen("libX11.so", RTLD_LAZY);
    if (!xlib) return {};

    typedef Display* (*XOpenDisplayFn)(const char*);
    typedef int (*XQueryPointerFn)(Display*, Window, Window*, Window*, int*, int*, int*, int*, unsigned int*);
    typedef void (*XCloseDisplayFn)(Display*);

    auto XOpenDisplay = (XOpenDisplayFn)dlsym(xlib, "XOpenDisplay");
    auto XQueryPointer = (XQueryPointerFn)dlsym(xlib, "XQueryPointer");
    auto XCloseDisplay = (XCloseDisplayFn)dlsym(xlib, "XCloseDisplay");

    if (!XOpenDisplay || !XQueryPointer || !XCloseDisplay) {
        dlclose(xlib);
        return {};
    }

    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) {
        dlclose(xlib);
        return {};
    }

    Window root, child;
    int rx, ry, wx, wy;
    unsigned int mask;
    if (XQueryPointer(dpy, DefaultRootWindow(dpy), &root, &child, &rx, &ry, &wx, &wy, &mask)) {
        XCloseDisplay(dpy);
        dlclose(xlib);
        return {rx, ry};
    }

    XCloseDisplay(dpy);
    dlclose(xlib);
#endif
    return {};
}

static QPoint getCursorPosGNOME() {
    QDBusInterface iface("org.gnome.Shell", "/org/gnome/Shell", "org.gnome.Shell");
    if (iface.isValid()) {
        auto reply = iface.call("Eval", "try { let [x, y, mask] = global.get_pointer(); JSON.stringify({x, y}); } catch(e) { JSON.stringify({error: e.message}); }");
        if (reply.arguments().size() >= 2) {
            bool ok = reply.arguments().at(0).toBool();
            if (ok) {
                QString json = reply.arguments().at(1).toString();
                // Parse {"x": 123, "y": 456}
                int xIdx = json.indexOf("\"x\":");
                int yIdx = json.indexOf("\"y\":");
                if (xIdx >= 0 && yIdx >= 0) {
                    int x = json.mid(xIdx + 5).split(',')[0].trimmed().toInt();
                    int y = json.mid(yIdx + 5).replace('}', "").trimmed().toInt();
                    return {x, y};
                }
            }
        }
    }
    return {};
}

static QPoint getCursorPos() {
    QString session = qgetenv("XDG_SESSION_TYPE").toLower();
    if (session == "x11" || session == "x") {
        return getCursorPosX11();
    }

    if (session == "wayland") {
        QString desktop = qgetenv("XDG_CURRENT_DESKTOP").toLower();
        if (desktop.contains("gnome")) {
            return getCursorPosGNOME();
        }
    }

    // Fallback: try X11 even if we think we're on Wayland
    // (could be XWayland or misdetected)
    QPoint x11 = getCursorPosX11();
    if (!x11.isNull()) return x11;

    // Last resort: center of primary screen
    return {};
}

class SpotlightOverlay : public QWidget {
    Q_OBJECT
public:
    explicit SpotlightOverlay(QPoint cursorPos, QWidget* parent = nullptr)
        : QWidget(parent), m_cursorPos(cursorPos), m_radius(0), m_opacity(1.0)
    {
        setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setMouseTracking(true);

        QRect screenRect = qApp->primaryScreen()->geometry();
        for (auto* screen : qApp->screens()) {
            screenRect = screenRect.united(screen->geometry());
        }
        setGeometry(screenRect);

        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, &SpotlightOverlay::animate);
        m_timer->start(16); // ~60fps

        m_fadeTimer = new QTimer(this);
        connect(m_fadeTimer, &QTimer::timeout, this, [this]() {
            m_fadeProgress += 0.03;
            if (m_fadeProgress >= 1.0) {
                m_fadeTimer->stop();
                close();
            }
            update();
        });

        m_doneTimer = new QTimer(this);
        m_doneTimer->setSingleShot(true);
        connect(m_doneTimer, &QTimer::timeout, this, [this]() {
            m_fadeTimer->start(16);
        });
    }

protected:
    void mousePressEvent(QMouseEvent*) override {
        if (m_fadeTimer->isActive()) {
            close();
        } else {
            m_doneTimer->start(100);
        }
    }

    void keyPressEvent(QKeyEvent* e) override {
        if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Space) {
            if (m_fadeTimer->isActive()) {
                close();
            } else {
                m_doneTimer->start(100);
            }
        }
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        // Dim overlay
        QColor bg(0, 0, 0, (int)(m_opacity * 180 * (1.0 - m_fadeProgress * 0.5)));
        painter.fillRect(rect(), bg);

        if (m_radius > 0) {
            // Spotlight circle at cursor position
            QPoint center = m_cursorPos - geometry().topLeft();

            // Clear the spotlight area (transparent circle)
            QPainterPath path;
            path.addEllipse(center, m_radius, m_radius);
            painter.setCompositionMode(QPainter::CompositionMode_Clear);
            painter.fillPath(path, Qt::white);

            // Draw animated rings
            painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
            for (int i = 0; i < 3; i++) {
                int ringRadius = (int)(m_radius * (0.7 + i * 0.3));
                double alpha = (1.0 - m_fadeProgress) * (1.0 - i * 0.25) * 200;
                painter.setPen(QPen(QColor(255, 255, 255, (int)alpha), 3));
                painter.drawEllipse(center, ringRadius, ringRadius);
            }

            // Draw crosshair lines
            painter.setPen(QPen(QColor(255, 255, 255, (int)(150 * (1.0 - m_fadeProgress))), 2));
            int crossLen = m_radius * 0.3;
            painter.drawLine(center.x() - crossLen, center.y(), center.x() + crossLen, center.y());
            painter.drawLine(center.x(), center.y() - crossLen, center.x(), center.y() + crossLen);
        }
    }

private Q_SLOTS:
    void animate() {
        m_progress += 0.02;
        if (m_progress < 0.3) {
            // Expand phase
            m_radius = 200 * (m_progress / 0.3);
        } else if (m_progress < 0.7) {
            // Hold phase - pulse
            double t = (m_progress - 0.3) / 0.4;
            m_radius = 200 + 30 * qSin(t * M_PI * 4);
        } else if (m_progress < 1.0) {
            // Contract phase
            double t = (m_progress - 0.7) / 0.3;
            m_radius = 200 * (1.0 - t);
        } else {
            // Done, fade out
            m_doneTimer->start(100);
            m_timer->stop();
            return;
        }
        update();
    }

private:
    QPoint m_cursorPos;
    double m_radius = 0;
    double m_progress = 0;
    double m_opacity = 1.0;
    double m_fadeProgress = 0;
    QTimer* m_timer;
    QTimer* m_fadeTimer;
    QTimer* m_doneTimer;
};

#include "cursorfinder.moc"

void runCursorFinder(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tuxsuite-cursorfinder");

    QPoint pos = getCursorPos();

    // If we got a valid position, adjust it for the screen geometry offset
    QRect screenRect = qApp->primaryScreen()->geometry();
    for (auto* screen : qApp->screens()) {
        if (screen->geometry().contains(pos)) {
            screenRect = screenRect.united(screen->geometry());
            break;
        }
    }

    if (!pos.isNull()) {
        pos -= screenRect.topLeft();
    } else {
        pos = {screenRect.width() / 2, screenRect.height() / 2};
    }

    SpotlightOverlay overlay(pos);
    overlay.show();

    app.exec();
}
