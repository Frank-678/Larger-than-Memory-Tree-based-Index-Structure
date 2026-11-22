#ifdef _WIN32
#include <windows.h>
#endif
#include <iostream>
#include <string>
#include "test_helpers.h"

// Declare test suites (defined in separate compilation units)
void RunAllCorrectnessTests();
void RunAllBenchmarks();
void RunResearchBenchmarks();
bool RunEncodingBenchmarks();

namespace {
void PrintUsage(const char* program) {
    std::cout << "Usage: " << program << " [--tests | --benchmarks | --research | --encoding | --all | --help]\n"
              << "  --tests       Run correctness checks only\n"
              << "  --benchmarks  Generate all benchmark CSV datasets\n"
              << "  --research    Generate SACR baseline, ablation, and sensitivity data\n"
              << "  --encoding    Compare robust SACR and bit-encoded victim selection\n"
              << "  --all         Run correctness tests and benchmarks (default)\n"
              << "  --help        Show this message\n";
}
}

int main(int argc, char* argv[]) {
    #ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    #endif

    bool run_tests = true;
    bool run_benchmarks = true;
    bool run_research_only = false;

    if (argc > 2) {
        PrintUsage(argv[0]);
        return 2;
    }
    if (argc == 2) {
        const std::string option = argv[1];
        if (option == "--tests" || option == "--test") {
            run_benchmarks = false;
        } else if (option == "--benchmarks" || option == "--benchmark") {
            run_tests = false;
        } else if (option == "--research") {
            run_tests = false;
            run_benchmarks = false;
            run_research_only = true;
        } else if (option == "--encoding") {
            return RunEncodingBenchmarks() ? 0 : 1;
        } else if (option == "--all") {
            // Keep the default behaviour.
        } else if (option == "--help" || option == "-h") {
            PrintUsage(argv[0]);
            return 0;
        } else {
            std::cerr << "Unknown option: " << option << "\n";
            PrintUsage(argv[0]);
            return 2;
        }
    }

    std::cout << "==========================================" << std::endl;
    std::cout << "  LTM B+ Tree - Research Prototype" << std::endl;
    std::cout << "==========================================" << std::endl;

    if (run_tests) {
        RunAllCorrectnessTests();
        PrintTestSummary();
    }

    if (run_benchmarks) {
        RunAllBenchmarks();
    }
    if (run_research_only) {
        RunResearchBenchmarks();
    }

    std::cout << "\nRequested tasks completed." << std::endl;
    return g_fail_count > 0 ? 1 : 0;
}
