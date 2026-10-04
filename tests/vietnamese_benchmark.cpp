#include "vietnamese/vietnamese_input_method.hpp"
#include "vietnamese/vietnamese_phonology.hpp"
#include "vietnamese/unicode.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using vipy::InputMethod;
using vipy::vietnamese::VietnameseInputMethod;
using Clock = std::chrono::steady_clock;

namespace {

constexpr int warmupBatches = 5;
constexpr int measuredBatches = 30;
constexpr int repetitionsPerBatch = 100;
constexpr int stripToneIterations = 100000;
constexpr int canGrowIterations = 100000;

struct Workload {
    const char *name;
    InputMethod method;
    std::string keys;
    int backspaces = 0;
    bool commit = false;
    bool spellCheck = false;
    bool autoDecompose = false;
    bool macro = false;
    std::string expectedPreedit;
};

struct Results {
    std::string name;
    std::vector<int64_t> keySamples;
    std::vector<int64_t> backspaceSamples;
    std::vector<int64_t> commitSamples;
    uint64_t checksum = 0;
};

int64_t percentile(std::vector<int64_t> values, double fraction) {
    std::sort(values.begin(), values.end());
    if (fraction == 0.50 && values.size() % 2 == 0) {
        const auto middle = values.size() / 2;
        return values[middle - 1] +
               (values[middle] - values[middle - 1]) / 2;
    }
    const auto index = static_cast<size_t>(
        fraction * static_cast<double>(values.size() - 1));
    return values[index];
}

void run(const Workload &workload, Results &results) {
    VietnameseInputMethod engine(workload.method);
    engine.setConfig("enable_spell_check", workload.spellCheck);
    engine.setConfig("enable_auto_decompose", workload.autoDecompose);
    engine.setConfig("enable_macro", workload.macro);
    if (workload.macro) {
        engine.setMacroFile("vietnamese.macro");
    }

    results.name = workload.name;
    const int batchCount = warmupBatches + measuredBatches;

    for (int batch = 0; batch < batchCount; ++batch) {
        const bool record = batch >= warmupBatches;
        engine.reset();
        for (int repetition = 0; repetition < repetitionsPerBatch;
             ++repetition) {
            engine.reset();
            for (char key : workload.keys) {
                const auto start = Clock::now();
                auto result = engine.processKey(std::string(1, key));
                const auto stop = Clock::now();
                if (record) {
                    results.keySamples.push_back(
                        std::chrono::duration_cast<std::chrono::nanoseconds>(
                            stop - start)
                            .count());
                }
                results.checksum +=
                    static_cast<uint64_t>(engine.preedit().size()) +
                    static_cast<uint64_t>(result.consumed);
            }

            for (int i = 0; i < workload.backspaces; ++i) {
                const auto start = Clock::now();
                auto result = engine.processKey("BackSpace");
                const auto stop = Clock::now();
                if (record) {
                    results.backspaceSamples.push_back(
                        std::chrono::duration_cast<std::chrono::nanoseconds>(
                            stop - start)
                            .count());
                }
                results.checksum +=
                    static_cast<uint64_t>(engine.preedit().size()) +
                    static_cast<uint64_t>(result.consumed);
            }

            if (engine.preedit() != workload.expectedPreedit) {
                std::cerr << "Unexpected preedit in workload "
                          << workload.name << ": " << engine.preedit()
                          << '\n';
                std::exit(1);
            }

            if (workload.commit) {
                const auto start = Clock::now();
                const std::string committed = engine.commitText();
                const auto stop = Clock::now();
                if (record) {
                    results.commitSamples.push_back(
                        std::chrono::duration_cast<std::chrono::nanoseconds>(
                            stop - start)
                            .count());
                }
                results.checksum += committed.size();
            }
        }
    }
}

void printMetric(const std::string &workload, const char *operation,
                 const std::vector<int64_t> &samples) {
    if (samples.empty()) {
        return;
    }
    const auto [minimum, maximum] =
        std::minmax_element(samples.begin(), samples.end());
    std::cout << workload << ',' << operation << ',' << samples.size() << ','
              << percentile(samples, 0.50) << ','
              << percentile(samples, 0.95) << ','
              << percentile(samples, 0.99) << ',' << *minimum << ',' << *maximum
              << '\n';
}

void writeRawMetric(std::ostream &out, const std::string &workload,
                    const char *operation,
                    const std::vector<int64_t> &samples) {
    for (size_t i = 0; i < samples.size(); ++i) {
        out << workload << ',' << operation << ',' << i << ',' << samples[i]
            << '\n';
    }
}

int runStripToneBenchmark() {
    using vipy::vietnamese::VietnamesePhonology;
    VietnamesePhonology phonology;
    struct StripToneWorkload {
        const char *name;
        std::string input;
        const char *expected;
    };
    const std::array<StripToneWorkload, 4> workloads = {{
        {"strip-tone-nfc", "tiếng", "tiêng"},
        {"strip-tone-nfd", vipy::unicode::toUtf8(vipy::unicode::nfd("tiếng")),
         "tiêng"},
        {"strip-tone-long-nfc", "nguyễnđường", "nguyênđương"},
        {"strip-tone-long-nfd",
         vipy::unicode::toUtf8(vipy::unicode::nfd("nguyễnđường")),
         "nguyênđương"},
    }};

    std::cout << "workload,iterations,batches,median_ns_per_call,"
                 "p95_ns_per_call,checksum\n";
    for (const auto &workload : workloads) {
        if (phonology.stripTone(workload.input) != workload.expected) {
            std::cerr << "Unexpected stripTone result in workload "
                      << workload.name << '\n';
            return 1;
        }
        std::vector<int64_t> samples;
        samples.reserve(measuredBatches);
        size_t checksum = 0;
        for (int batch = 0; batch < warmupBatches + measuredBatches; ++batch) {
            const auto start = Clock::now();
            for (int i = 0; i < stripToneIterations; ++i) {
                checksum += phonology.stripTone(workload.input).size();
            }
            const auto stop = Clock::now();
            if (batch >= warmupBatches) {
                const auto elapsed =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(
                        stop - start)
                        .count();
                samples.push_back(elapsed / stripToneIterations);
            }
        }
        std::cout << workload.name << ',' << stripToneIterations << ','
                  << measuredBatches << ',' << percentile(samples, 0.50)
                  << ',' << percentile(samples, 0.95) << ',' << checksum
                  << '\n';
    }
    return 0;
}

int runCanGrowBenchmark() {
    using vipy::vietnamese::VietnamesePhonology;
    VietnamesePhonology phonology;
    const std::array<std::pair<const char *, std::string>, 8> workloads = {{
        {"can-grow-vowel-prefix", "iê"},
        {"can-grow-rhyme-prefix", "nghiê"},
        {"can-grow-valid-rhyme", "nghiêng"},
        {"can-grow-eight-codepoints", "nghiêung"},
        {"can-grow-invalid", "nghiêungx"},
        {"can-grow-tone-marked", "nghiếng"},
        {"can-grow-long-input", "nghiêungxthij"},
        {"can-grow-nfd", vipy::unicode::toUtf8(vipy::unicode::nfd("nghiêng"))},
    }};

    std::cout << "workload,iterations,batches,median_ns_per_call,"
                 "p95_ns_per_call,expected,checksum\n";
    for (const auto &[name, input] : workloads) {
        const bool expected = name != std::string("can-grow-invalid") &&
                              name != std::string("can-grow-long-input") &&
                              name != std::string("can-grow-eight-codepoints");
        if (phonology.canGrow(input) != expected) {
            std::cerr << "Unexpected canGrow result in workload " << name
                      << '\n';
            return 1;
        }
        std::vector<int64_t> samples;
        samples.reserve(measuredBatches);
        size_t checksum = 0;
        for (int batch = 0; batch < warmupBatches + measuredBatches; ++batch) {
            const auto start = Clock::now();
            for (int i = 0; i < canGrowIterations; ++i) {
                checksum += phonology.canGrow(input);
            }
            const auto stop = Clock::now();
            if (batch >= warmupBatches) {
                const auto elapsed =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(
                        stop - start)
                        .count();
                samples.push_back(elapsed / canGrowIterations);
            }
        }
        std::cout << name << ',' << canGrowIterations << ','
                  << measuredBatches << ',' << percentile(samples, 0.50)
                  << ',' << percentile(samples, 0.95) << ','
                  << expected << ',' << checksum << '\n';
    }
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    if (argc == 2 && std::string(argv[1]) == "--startup-only") {
        const auto start = Clock::now();
        VietnameseInputMethod engine;
        const auto stop = Clock::now();
        std::cout << "startup_ns,"
                  << std::chrono::duration_cast<std::chrono::nanoseconds>(
                         stop - start)
                         .count()
                  << '\n';
        return 0;
    }

    if (argc == 2 && std::string(argv[1]) == "--strip-tone-only") {
        return runStripToneBenchmark();
    }

    if (argc == 2 && std::string(argv[1]) == "--can-grow-only") {
        return runCanGrowBenchmark();
    }

    if (argc != 1 && argc != 3) {
        std::cerr << "Usage: vipy-vietnamese-benchmark "
                     "[--startup-only | --strip-tone-only | --can-grow-only "
                     "| --raw-file PATH]\n";
        return 2;
    }

    std::ofstream rawFile;
    const bool writeRaw = argc == 3;
    if (argc == 3) {
        if (std::string(argv[1]) != "--raw-file") {
            std::cerr << "Unknown option: " << argv[1] << '\n';
            return 2;
        }
        rawFile.open(argv[2]);
        if (!rawFile) {
            std::cerr << "Cannot open raw sample output: " << argv[2] << '\n';
            return 2;
        }
        rawFile << "workload,operation,sample,elapsed_ns\n";
    }

    const std::vector<Workload> workloads = {
        {"telex-tieengs", InputMethod::Telex, "tieengs", 0, false, false,
         false, false, "tiếng"},
        {"telex-dduowngf", InputMethod::Telex, "dduowngf", 0, false, false,
         false, false, "đường"},
        {"vni-du7ng2", InputMethod::Vni, "du7ng2", 0, false, false, false,
         false, "dừng"},
        {"vni-a8", InputMethod::Vni, "a8", 0, false, false, false, false,
         "ă"},
        {"plain-literal", InputMethod::Telex, "abcxyz", 0, false, false,
         false, false, "abcxyz"},
        {"backspace", InputMethod::Telex, "tieensfjs", 1, true, false, false,
         false, "tiế"},
        {"backspace-many", InputMethod::Telex, "tieensfjs", 4, true, false,
         false, false, ""},
        {"commit-spellcheck-valid", InputMethod::Telex, "tieengs", 0, true,
         true, false, false, "tiếng"},
        {"commit-spellcheck", InputMethod::Telex, "tieengx", 0, true, true,
         false, false, "tiễng"},
        {"commit-no-spellcheck", InputMethod::Telex, "tieengx", 0, true,
         false, false, false, "tiễng"},
        {"commit-macro", InputMethod::Telex, "ko", 0, true, false, false,
         true, "ko"},
        {"commit-no-macro", InputMethod::Telex, "ko", 0, true, false, false,
         false, "ko"},
        {"long-input", InputMethod::Telex, "nguyeenxthij", 0, false, false,
         false, false, "nguyeenxthij"},
    };

    std::cout << "workload,operation,samples,median_ns,p95_ns,p99_ns,min_ns,"
                 "max_ns\n";
    for (const auto &workload : workloads) {
        Results results;
        run(workload, results);
        printMetric(results.name, "process_key", results.keySamples);
        printMetric(results.name, "backspace", results.backspaceSamples);
        printMetric(results.name, "commit", results.commitSamples);
        if (rawFile) {
            writeRawMetric(rawFile, results.name, "process_key",
                           results.keySamples);
            writeRawMetric(rawFile, results.name, "backspace",
                           results.backspaceSamples);
            writeRawMetric(rawFile, results.name, "commit",
                           results.commitSamples);
        }
        if (results.checksum == 0) {
            return 1;
        }
    }
    if (writeRaw) {
        rawFile.flush();
        if (!rawFile) {
            std::cerr << "Failed while writing raw benchmark samples\n";
            return 2;
        }
    }
}
