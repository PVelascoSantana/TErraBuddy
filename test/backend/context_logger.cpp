/** @file context_logger.cpp
 *  @brief Tests v2 records and context metadata against a temporary LittleFS shim.
 *  @details Ensures old logs survive and logging never resumes without identified profile metadata.
 */

#include "DataLogger.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cassert>
#include <string>
#include <cstring>
LittleFSShim LittleFS;
SerialShim Serial;

std::string read(const std::string& path) {
    std::ifstream in(path, std::ios::binary);

    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const std::string root = argv[1];
    LittleFS.setRoot(root);
    std::filesystem::create_directories(root + "/logs");
    const std::string old = "original,old,experiment\n";
    {
        std::ofstream f(root + "/logs/monitoring.csv", std::ios::binary);
        f << old;
    }

    DataLogger logger;
    assert(logger.begin());
    assert(!logger.record("2,1,boston_fern,deadbeef,first"));
    assert(logger.context(123, 1, 12345, "{\"slug\":\"boston_fern\",\"temperature\":{\"optimal_min\":17}}"));
    assert(logger.record("2,1,boston_fern,00003039,first"));
    assert(logger.event("first boot"));
    assert(logger.context(123, 2, 67890,
                          "{\"slug\":\"custom\",\"persistence\":{\"light\":{\"optimal_max\":3600}}}"));
    assert(logger.record("2,2,custom,00010932,new"));
    assert(read(root + "/logs/monitoring.csv") == old);
    const std::string v2 = read(root + "/logs/monitoring_v2.csv");
    assert(v2.find("schema_version,context_generation,profile_slug,profile_hash,boot,") == 0);
    assert(v2.find("2,1,boston_fern,00003039,first\n") != std::string::npos);
    assert(v2.find("2,2,custom,00010932,new\n") != std::string::npos);
    const std::string metadata = read(root + "/logs/contexts.jsonl");
    assert(metadata.find("\"generation\":1") != std::string::npos &&
           metadata.find("\"generation\":2") != std::string::npos);
    assert(metadata.back() == '\n');
    // Reinitialisation must not silently resume the prior boot's context.
    assert(logger.begin());
    assert(!logger.record("2,2,custom,00010932,unidentified"));
    assert(logger.context(124, 2, 67890,
                          "{\"slug\":\"custom\",\"persistence\":{\"light\":{\"optimal_max\":3600}}"));
    assert(logger.record("2,2,custom,00010932,still-known"));
    const std::string refreshed = read(root + "/logs/contexts.jsonl");
    assert(refreshed.find(metadata) == 0 && refreshed.find("\"boot_id\":\"0000007c\"") != std::string::npos);
    // An incomplete context is detected, without truncating or rewriting the archive.
    {
        std::ofstream f(root + "/logs/contexts.jsonl", std::ios::app);
        f << "broken";
    }

    assert(logger.begin() && logger.blocked());
    assert(!logger.record("should-not-write"));
    assert(read(root + "/logs/contexts.jsonl") == refreshed + "broken");
    assert(read(root + "/logs/monitoring.csv") == old);
    const std::string full = root + "/full";
    std::filesystem::create_directories(full + "/logs");
    const std::string legacy(DataLogger::CSV_LIMIT - 100, 'L');
    {
        std::ofstream f(full + "/logs/monitoring.csv", std::ios::binary);
        f << legacy;
    }

    LittleFS.setRoot(full);
    DataLogger capped;
    assert(!capped.begin()); // The combined CSV allowance cannot silently expand.
    assert(read(full + "/logs/monitoring.csv") == legacy);
    const std::string metadataLimit = root + "/metadata_limit";
    std::filesystem::create_directories(metadataLimit + "/logs");
    const std::string retained(DataLogger::EVENT_LIMIT - 8, 'C');
    {
        std::ofstream f(metadataLimit + "/logs/contexts.jsonl", std::ios::binary);
        f << retained << '\n';
    }

    LittleFS.setRoot(metadataLimit);
    DataLogger metered;
    assert(metered.begin());
    assert(!metered.context(123, 1, 12345, "{\"slug\":\"boston_fern\"}"));
    assert(metered.blocked());
    assert(read(metadataLimit + "/logs/contexts.jsonl") == retained + '\n');
    std::cout << "v2 CSV / metadata / legacy / LOG_START / partial-line / shared-size limits passed\n";
}
