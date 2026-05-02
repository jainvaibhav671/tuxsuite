#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QTextEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QClipboard>
#include <QMessageBox>
#include <QTimer>
#include <tesseract/baseapi.h>
#include <leptonica/allheaders.h>
#include "../common/screenshot.hpp"
#include <iostream>

class OCRWindow : public QWidget {
    Q_OBJECT
public:
    explicit OCRWindow(QWidget* parent = nullptr) : QWidget(parent) {
        setWindowTitle("PowerCLI - Image to Text");
        setMinimumSize(600, 500);

        auto layout = new QVBoxLayout(this);

        auto topLayout = new QHBoxLayout();
        m_captureBtn = new QPushButton("Capture Again", this);
        m_captureBtn->setMinimumHeight(40);
        connect(m_captureBtn, &QPushButton::clicked, this, &OCRWindow::captureAndOCR);
        topLayout->addWidget(m_captureBtn);

        m_copyBtn = new QPushButton("Copy to Clipboard", this);
        m_copyBtn->setEnabled(false);
        connect(m_copyBtn, &QPushButton::clicked, this, &OCRWindow::copyToClipboard);
        topLayout->addWidget(m_copyBtn);
        layout->addLayout(topLayout);

        m_status = new QLabel("Initializing...", this);
        layout->addWidget(m_status);

        m_progress = new QProgressBar(this);
        m_progress->setVisible(false);
        layout->addWidget(m_progress);

        m_output = new QTextEdit(this);
        m_output->setReadOnly(true);
        m_output->setPlaceholderText("OCR results will appear here...");
        layout->addWidget(m_output);

        m_tess = std::make_unique<tesseract::TessBaseAPI>();
        int rc = m_tess->Init(nullptr, "eng");
        if (rc != 0) {
            m_status->setText("Error: Failed to initialize Tesseract. Ensure 'eng' traineddata is installed.");
            m_tess.reset();
        }
    }

    void autoStart() {
        if (!m_tess) return;
        QTimer::singleShot(500, this, &OCRWindow::captureAndOCR);
    }

private Q_SLOTS:
    void captureAndOCR() {
        if (!m_tess) {
            QMessageBox::warning(this, "Error", "Tesseract not initialized");
            return;
        }

        m_captureBtn->setEnabled(false);
        m_progress->setVisible(true);
        m_progress->setValue(0);

        hide();
        QApplication::processEvents();

        m_status->setText("Select region...");
        m_progress->setValue(10);

        ScreenshotResult result = Screenshot::captureRegion();

        if (result.cancelled) {
            showWindow();
            m_status->setText("Capture cancelled");
            m_captureBtn->setEnabled(true);
            m_progress->setVisible(false);
            return;
        }

        if (!result.ok()) {
            showWindow();
            m_status->setText("Failed to capture screenshot. No supported backend found.");
            m_captureBtn->setEnabled(true);
            m_progress->setVisible(false);
            return;
        }

        m_status->setText("Running OCR...");
        m_progress->setValue(50);

        QImage image(result.file);
        Screenshot::removeTempFile(result.file);

        if (image.isNull()) {
            showWindow();
            m_status->setText("Failed to load screenshot");
            m_captureBtn->setEnabled(true);
            m_progress->setVisible(false);
            return;
        }

        PIX* pix = qImageToPix(image);
        if (!pix) {
            showWindow();
            m_status->setText("Failed to convert image");
            m_captureBtn->setEnabled(true);
            m_progress->setVisible(false);
            return;
        }

        m_tess->SetImage(pix);
        char* text = m_tess->GetUTF8Text();
        float confidence = m_tess->MeanTextConf();
        pixDestroy(&pix);

        if (text) {
            QString textResult = QString::fromUtf8(text);
            delete[] text;

            m_output->setText(textResult);
            m_status->setText(QString("OCR complete (confidence: %1%)").arg(confidence, 0, 'f', 1));
            m_copyBtn->setEnabled(true);
            m_captureBtn->setEnabled(true);
            m_progress->setVisible(false);
            showWindow();
        } else {
            showWindow();
            m_status->setText("No text detected in region");
            m_captureBtn->setEnabled(true);
            m_progress->setVisible(false);
        }
    }

    void copyToClipboard() {
        QApplication::clipboard()->setText(m_output->toPlainText());
        m_status->setText("Copied to clipboard");
    }

    void showWindow() {
        show();
        raise();
        activateWindow();
    }

private:
    PIX* qImageToPix(const QImage& image) {
        QImage converted = image.convertToFormat(QImage::Format_RGB888);
        PIX* pix = pixCreate(converted.width(), converted.height(), 32);

        for (int y = 0; y < converted.height(); y++) {
            const uchar* line = converted.constScanLine(y);
            l_uint32* data = pixGetData(pix);
            l_int32 wpl = pixGetWpl(pix);
            l_uint32* prow = data + y * wpl;
            for (int x = 0; x < converted.width(); x++) {
                l_int32 r = line[x * 3];
                l_int32 g = line[x * 3 + 1];
                l_int32 b = line[x * 3 + 2];
                SET_DATA_BYTE(prow + x, COLOR_RED, r);
                SET_DATA_BYTE(prow + x, COLOR_GREEN, g);
                SET_DATA_BYTE(prow + x, COLOR_BLUE, b);
            }
        }
        return pix;
    }

    std::unique_ptr<tesseract::TessBaseAPI> m_tess;
    QPushButton* m_captureBtn;
    QPushButton* m_copyBtn;
    QLabel* m_status;
    QProgressBar* m_progress;
    QTextEdit* m_output;
};

#include "main.moc"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("power-ocr");

    OCRWindow window;
    window.show();
    window.autoStart();

    return app.exec();
}
