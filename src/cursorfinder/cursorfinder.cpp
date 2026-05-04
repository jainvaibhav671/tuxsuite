#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QShowEvent>
#include <QCursor>
#include <cmath>
#include <iostream>

class SpotlightOverlay : public QWidget {
    Q_OBJECT
public:
    explicit SpotlightOverlay(QWidget* parent = nullptr)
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
    void enterEvent(QEnterEvent* e) override {
        m_cursorPos = e->position().toPoint();
        if (!m_started) {
            m_started = true;
            m_timer->start(16);
            update();
        }
    }

    void mouseMoveEvent(QMouseEvent* e) override {
        if (!m_started) {
            m_cursorPos = e->pos();
            m_started = true;
            m_timer->start(16);
        } else {
            m_cursorPos = e->pos();
        }
        update();
    }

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

        QColor bg(0, 0, 0, (int)(160 * (1.0 - m_fadeProgress * 0.5)));
        painter.fillRect(rect(), bg);

        if (m_radius > 0) {
            painter.setCompositionMode(QPainter::CompositionMode_Clear);
            painter.setPen(Qt::NoPen);
            painter.setBrush(Qt::white);
            painter.drawEllipse(m_cursorPos, m_radius, m_radius);
        }
    }

private Q_SLOTS:
    void animate() {
        m_progress += 0.02;
        if (m_progress < 0.8) {
            double t = m_progress / 0.8;
            t = 1.0 - t * t;
            m_radius = 400 * t + 80 * (1.0 - t);
        } else {
            m_radius = 80;
            double t = (m_progress - 0.8) / 0.2;
            if (t < 0.5) {
                m_radius = 80 + 20 * t * 2;
            } else {
                m_radius = 100 - 20 * (t - 0.5) * 2;
            }
        }
        if (m_progress >= 1.5) {
            m_doneTimer->start(100);
            m_timer->stop();
            return;
        }
        update();
    }

private:
    QPoint m_cursorPos;
    bool m_started = false;
    double m_radius = 400;
    double m_progress = 0;
    double m_fadeProgress = 0;
    QTimer* m_timer;
    QTimer* m_fadeTimer;
    QTimer* m_doneTimer;
};

#include "cursorfinder.moc"

void runCursorFinder(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tuxsuite-cursorfinder");

    SpotlightOverlay overlay;
    overlay.show();

    app.exec();
}
