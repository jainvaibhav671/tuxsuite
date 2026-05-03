#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QClipboard>
#include <QProcess>
#include <QTimer>
#include <QPushButton>
#include <QFile>
#include <QDBusInterface>
#include <QDBusReply>
#include <QEventLoop>
#include <QDBusConnection>
#include "../common/screenshot.hpp"
#include <iostream>

class PickerOverlay : public QWidget {
    Q_OBJECT
public:
    explicit PickerOverlay(const QImage& screenshot, QWidget* parent = nullptr) : QWidget(parent), m_screenshot(screenshot) {
        setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
        setCursor(Qt::CrossCursor);
        setAttribute(Qt::WA_DeleteOnClose);
        setMouseTracking(true);

        auto geom = qApp->primaryScreen()->geometry();
        for (auto* screen : qApp->screens()) {
            geom = geom.united(screen->geometry());
        }
        setGeometry(geom);

        m_hexLabel = new QLabel(this);
        m_hexLabel->setStyleSheet("background: rgba(0,0,0,180); color: white; font: bold 14px monospace; padding: 6px 12px; border-radius: 4px;");
        m_hexLabel->raise();
        m_hexLabel->hide();
    }

signals:
    void colorPicked(const QString& hex);

protected:
    void mouseMoveEvent(QMouseEvent* e) override {
        m_cursorPos = e->pos();
        m_hexLabel->show();
        update();
    }

    void mousePressEvent(QMouseEvent*) override {
        if (m_cursorPos.isNull() || m_screenshot.isNull()) return;

        double scaleX = (double)m_screenshot.width() / width();
        double scaleY = (double)m_screenshot.height() / height();

        int sx = (int)(m_cursorPos.x() * scaleX);
        int sy = (int)(m_cursorPos.y() * scaleY);
        sx = qBound(0, sx, m_screenshot.width() - 1);
        sy = qBound(0, sy, m_screenshot.height() - 1);

        QRgb pixel = m_screenshot.pixel(sx, sy);
        QString hex = QColor(pixel).name(QColor::HexRgb).toUpper();
        emit colorPicked(hex);
        close();
    }

    void keyPressEvent(QKeyEvent* e) override {
        if (e->key() == Qt::Key_Escape) {
            emit colorPicked(QString());
            close();
        }
    }

    void paintEvent(QPaintEvent*) override {
        if (m_screenshot.isNull()) return;

        QPainter painter(this);
        painter.drawImage(rect(), m_screenshot.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        painter.fillRect(rect(), QColor(0, 0, 0, 60));

        if (m_cursorPos.isNull()) return;

        const int magSize = 120;

        painter.setPen(QPen(Qt::white, 2));
        painter.setBrush(QBrush());
        painter.drawEllipse(m_cursorPos, magSize / 2, magSize / 2);

        QPainterPath clipPath;
        clipPath.addEllipse(m_cursorPos, magSize / 2 - 2, magSize / 2 - 2);
        painter.setClipPath(clipPath);

        double scaleX = (double)m_screenshot.width() / width();
        double scaleY = (double)m_screenshot.height() / height();

        int srcW = (int)(magSize / 8 / scaleX);
        int srcH = (int)(magSize / 8 / scaleY);
        int srcX = (int)(m_cursorPos.x() * scaleX) - srcW / 2;
        int srcY = (int)(m_cursorPos.y() * scaleY) - srcH / 2;

        QRect srcRect(srcX, srcY, srcW, srcH);
        srcRect = srcRect.intersected(QRect(0, 0, m_screenshot.width(), m_screenshot.height()));

        QImage zoomed = m_screenshot.copy(srcRect).scaled(magSize, magSize, Qt::KeepAspectRatio, Qt::FastTransformation);

        int offsetX = m_cursorPos.x() - magSize / 2;
        int offsetY = m_cursorPos.y() - magSize / 2;
        painter.drawImage(offsetX, offsetY, zoomed);
        painter.setClipping(false);

        painter.setPen(QPen(Qt::red, 2));
        painter.drawLine(m_cursorPos.x() - 6, m_cursorPos.y(), m_cursorPos.x() + 6, m_cursorPos.y());
        painter.drawLine(m_cursorPos.x(), m_cursorPos.y() - 6, m_cursorPos.x(), m_cursorPos.y() + 6);

        int sx = qBound(0, (int)(m_cursorPos.x() * scaleX), m_screenshot.width() - 1);
        int sy = qBound(0, (int)(m_cursorPos.y() * scaleY), m_screenshot.height() - 1);
        QRgb pixel = m_screenshot.pixel(sx, sy);
        QColor color(pixel);
        QString hex = color.name(QColor::HexRgb).toUpper();

        m_hexLabel->setText(QString("%1\nRGB(%2, %3, %4)").arg(hex).arg(color.red()).arg(color.green()).arg(color.blue()));
        m_hexLabel->adjustSize();

        int labelX = m_cursorPos.x() + magSize / 2 + 8;
        int labelY = m_cursorPos.y() - m_hexLabel->height() / 2;
        if (labelX + m_hexLabel->width() > width()) labelX = m_cursorPos.x() - magSize / 2 - m_hexLabel->width() - 8;
        labelY = qBound(0, labelY, height() - m_hexLabel->height());
        m_hexLabel->move(labelX, labelY);
    }

private:
    QImage m_screenshot;
    QPoint m_cursorPos;
    QLabel* m_hexLabel;
};

class PickerWindow : public QWidget {
    Q_OBJECT
public:
    explicit PickerWindow(QWidget* parent = nullptr) : QWidget(parent) {
        setWindowTitle("PowerCLI - Color Picker");
        setMinimumSize(350, 150);

        auto layout = new QVBoxLayout(this);

        m_status = new QLabel("Picking color...", this);
        m_status->setAlignment(Qt::AlignCenter);
        layout->addWidget(m_status);

        m_resultLabel = new QLabel("Press ESC to cancel", this);
        m_resultLabel->setAlignment(Qt::AlignCenter);
        m_resultLabel->setFont(QFont("monospace", 12));
        layout->addWidget(m_resultLabel);

        m_colorPreview = new QLabel(this);
        m_colorPreview->setFixedSize(80, 80);
        m_colorPreview->setAlignment(Qt::AlignCenter);
        m_colorPreview->setStyleSheet("background-color: #000000; border: 2px solid gray; border-radius: 8px;");
        m_colorPreview->hide();
        layout->addWidget(m_colorPreview, 0, Qt::AlignCenter);

        m_copyBtn = new QPushButton("Copy HEX", this);
        m_copyBtn->hide();
        connect(m_copyBtn, &QPushButton::clicked, this, [this]() {
            QApplication::clipboard()->setText(m_currentHex);
            m_status->setText("Copied " + m_currentHex);
        });
        layout->addWidget(m_copyBtn, 0, Qt::AlignCenter);

        m_captureBtn = new QPushButton("Pick Again", this);
        m_captureBtn->hide();
        connect(m_captureBtn, &QPushButton::clicked, this, &PickerWindow::startPick);
        layout->addWidget(m_captureBtn, 0, Qt::AlignCenter);
    }

    void startPick() {
        std::cerr << "[picker] Starting color pick..." << std::endl;
        lower();
        QApplication::processEvents();

        QString hex = Screenshot::pickColorHex();
        std::cerr << "[picker] pickColorHex returned: " << hex.toStdString() << std::endl;

        if (hex.isEmpty()) {
            raise();
            m_status->setText("Failed to pick color. No supported backend found.");
            return;
        }

        m_currentHex = hex;
        m_resultLabel->setText(hex);
        m_colorPreview->setStyleSheet(QString("background-color: %1; border: 2px solid gray; border-radius: 8px;").arg(hex));
        m_colorPreview->show();
        m_copyBtn->show();
        m_captureBtn->show();
        m_status->setText("Picked " + hex);
        raise();
        activateWindow();
    }

private:
    QLabel* m_status;
    QLabel* m_resultLabel;
    QLabel* m_colorPreview;
    QPushButton* m_copyBtn;
    QPushButton* m_captureBtn;
    QString m_currentHex;
};

#include "picker.moc"

void runPicker(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tuxsuite-picker");

    PickerWindow window;
    window.show();
    QTimer::singleShot(500, &window, &PickerWindow::startPick);

    app.exec();
}
