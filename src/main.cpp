#include <iostream>

void runDaemon(int argc, char* argv[]);
void runTray(int argc, char* argv[]);
void runOCR(int argc, char* argv[]);
void runPicker(int argc, char* argv[]);
void runCursorFinder(int argc, char* argv[]);

static void printHelp() {
    std::cout << "TuxSuite - PowerToys for Linux\n"
              << "\n"
              << "Usage: power <command>\n"
              << "\n"
              << "Commands:\n"
              << "  daemon          Start clipboard monitoring daemon\n"
              << "  tray            Start system tray icon\n"
              << "  ocr             Launch screenshot OCR\n"
              << "  picker          Launch color picker\n"
              << "  cursor-finder   Spotlight your mouse cursor\n"
              << "  help            Show this help message\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printHelp();
        return 0;
    }

    std::string cmd = argv[1];
    if (cmd == "help" || cmd == "--help" || cmd == "-h") {
        printHelp();
        return 0;
    }

    if (cmd == "daemon") {
        runDaemon(argc - 1, argv + 1);
    } else if (cmd == "tray") {
        runTray(argc - 1, argv + 1);
    } else if (cmd == "ocr") {
        runOCR(argc - 1, argv + 1);
    } else if (cmd == "picker") {
        runPicker(argc - 1, argv + 1);
    } else if (cmd == "cursor-finder") {
        runCursorFinder(argc - 1, argv + 1);
    } else {
        std::cerr << "Unknown command: " << cmd << "\n";
        printHelp();
        return 1;
    }

    return 0;
}
