/** @file context_backend.cpp
 *  @brief Tests catalogue validation and volatile GPSAM context switching on the host.
 *  @details Filesystem and NVS shims make A–B–A, checkpoint invalidation and reboot cases repeatable.
 */

#include "Catalogue.h"
#include "ContextTransition.h"
#include "FilesystemAccess.h"
#include "StorageManager.h"
#include <LittleFS.h>
#include <Preferences.h>
#include <cassert>
#include <cstring>
#include <cmath>
#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>

LittleFSShim LittleFS;

struct Audit {
    bool invalidation = true, metadata = true;
    int deleted = 0, events = 0;
    std::string last;
};

bool invalidate(void* opaque) {
    auto& audit = *static_cast<Audit*>(opaque);

    if (!audit.invalidation)
        return false;
    Preferences prefs;
    prefs.begin("terrabuddy", false);
    ++audit.deleted;

    return (!prefs.isKey("checkpoint") || prefs.remove("checkpoint")) && !prefs.isKey("checkpoint");
}

bool metadata(void* opaque, const ContextCommand& command, uint32_t generation) {
    auto& audit = *static_cast<Audit*>(opaque);

    if (!audit.metadata)
        return false;
    ++audit.events;
    audit.last = std::to_string(generation) + ":" + command.canonical;

    return true;
}

uint32_t clockNow() {
    return 2000;
}

ContextCommand built(const char* slug, const SessionContext& current, const char* id) {
    ContextCommand cmd{};
    assert(Catalogue::candidate(slug, cmd));
    cmd.boot = current.boot;
    cmd.generation = current.generation;
    cmd.revision = current.revision;
    std::strcpy(cmd.id, id);

    return cmd;
}

void validateAll() {
    assert(FilesystemAccess::begin());
    assert(ProfileStore().begin());

    for (auto slug : Catalogue::SLUGS) {
        BotanicalProfile original{};
        assert(ProfileStore().load(slug, original));
        ContextCommand cmd{};
        assert(Catalogue::candidate(slug, cmd));
        assert(cmd.hash && !std::strcmp(cmd.candidate.slug, original.slug));
        assert(cmd.candidate.plant.id == original.plant.id);
        assert(std::fabs(cmd.candidate.plant.temperature.optimalMin.value -
                         original.plant.temperature.optimalMin.value) < 0.001f);
        JsonDocument doc;
        assert(!deserializeJson(doc, cmd.canonical));
        assert(!std::strcmp(doc["slug"].as<const char*>(), slug));
        std::cout << "builtin " << slug << " hash=" << cmd.hash << '\n';
    }

    assert(!Catalogue::builtin("../logs/monitoring.csv"));
    // The old 20 ms lock timeout returned PROFILE_UNAVAILABLE for a valid file.
    // Simulate logger ownership and verify the actual BUSY cause is distinguishable.
    std::atomic<bool> locked(false);
    std::thread logger([&] {
        FilesystemAccess::Guard guard;
        locked = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(170));
    });
    while (!locked)
        std::this_thread::yield();
    BoundedJsonAllocator allocator;
    JsonDocument document(&allocator);
    uint32_t hash = 0;
    Catalogue::ReadFailure failure = Catalogue::ReadFailure::None;
    assert(!Catalogue::read("boston_fern", document, hash, &failure));
    assert(failure == Catalogue::ReadFailure::Busy);
    logger.join();
    document.clear();
    assert(Catalogue::read("boston_fern", document, hash, &failure));
    assert(failure == Catalogue::ReadFailure::None);
}

bool custom(const std::string& json, ContextCommand& out) {
    JsonDocument request;
    auto error = deserializeJson(request, json);

    return !error && Catalogue::custom(request.as<JsonVariantConst>(), out);
}

void customCases(ContextCommand& valid) {
    assert(custom(
        R"({"base_slug":"boston_fern","overrides":{"name":"Nueva planta","temperature":{"optimal_max":26}}})",
        valid));
    assert(valid.candidate.provisional && !std::strcmp(valid.candidate.slug, "custom") &&
           valid.candidate.plant.id == 65535);
    JsonDocument original;
    uint32_t h = 0;
    assert(Catalogue::read("boston_fern", original, h));
    JsonDocument result;
    assert(!deserializeJson(result, valid.canonical));
    assert(result["temperature"]["optimal_max"]["confidence"] == "B");
    assert(result["soil_moisture"]["optimal_min"]["confidence"] ==
           original["soil_moisture"]["optimal_min"]["confidence"]);
    assert(result["temperature"]["optimal_min"]["confidence"] ==
           original["temperature"]["optimal_min"]["confidence"]);
    assert(result["persistence"]["soil_moisture"]["optimal_min"]["value"] ==
           original["persistence"]["soil_moisture"]["optimal_min"]["value"]);
    assert(!result["sources"].is<JsonArray>());
    assert(!custom(R"({"base_slug":"boston_fern","overrides":{"temperature":{"optimal_min":28}}})", valid));
    assert(!custom(R"({"base_slug":"boston_fern","overrides":{"temperature":{"critical_min":16}}})", valid));
    assert(
        !custom(R"({"base_slug":"boston_fern","overrides":{"soil_moisture":{"optimal_min":101}}})", valid));
    assert(!custom(
        R"({"base_slug":"boston_fern","overrides":{"persistence":{"temperature":{"critical_min":0}}}})",
        valid));
    assert(!custom(
        R"({"base_slug":"boston_fern","overrides":{"persistence":{"daily_light":{"below_optimal_days":49711}}}})",
        valid));
    assert(!custom(
        R"({"base_slug":"boston_fern","overrides":{"persistence":{"light":{"critical_max":1.5}}}})", valid));
    assert(!custom(R"({"base_slug":"boston_fern","overrides":{"light":{"critical_min":"invalid"}}})", valid));
    assert(!custom(R"({"base_slug":"../boston_fern","overrides":{"name":"Invalid"}})", valid));
    assert(!custom(R"({"base_slug":null,"overrides":{"name":"Incomplete"}})", valid));
    assert(!custom(
        R"({"base_slug":null,"overrides":{"name":"No unclaimed defaults","scientific_name":"","temperature":{},"soil_moisture":{},"light":{},"daily_light":{},"persistence":{}}})",
        valid));

    JsonDocument request;
    auto patch = request["overrides"].to<JsonObject>();
    patch["name"] = "Manual";
    patch["scientific_name"] = "";

    for (const char* key : {"temperature", "soil_moisture", "light", "daily_light"}) {
        for (const char* bound : {"critical_min", "optimal_min", "optimal_max", "critical_max"})
            patch[key][bound].set(original[key][bound]["value"]);
        for (const char* bound : {"critical_min", "optimal_min", "optimal_max", "critical_max"}) {
            if (!std::strcmp(key, "daily_light"))
                break;
            patch["persistence"][key][bound].set(original["persistence"][key][bound]["value"]);
        }
    }

    for (const char* bound : {"below_optimal_days", "above_optimal_days"})
        patch["persistence"]["daily_light"][bound].set(
            original["persistence"]["daily_light"][bound]["value"]);
    request["base_slug"] = nullptr;
    ContextCommand manual{};
    assert(Catalogue::custom(request.as<JsonVariantConst>(), manual));
    JsonDocument user;
    assert(!deserializeJson(user, manual.canonical));
    assert(user["user_defined"] == true && user["temperature"]["optimal_min"]["confidence"] == "B");
    assert(user["light"]["critical_min"]["value"].isNull() &&
           user["light"]["critical_min"]["confidence"] == "ND");
    assert(!std::strcmp(manual.candidate.scientificName, ""));
    std::cout << "custom derived/manual/invalid passed\n";
}

void hotReset(ContextCommand customCommand) {
    BotanicalProfile active{};
    assert(ProfileStore().load("boston_fern", active));
    ContextCommand a{};
    assert(Catalogue::candidate("boston_fern", a));
    SessionContext session;
    assert(session.begin(0x1234, active, a.hash, a.canonical));
    StorageManager storage;
    assert(storage.begin());
    PersistentData saved{};
    StorageManager::initialize(saved, a.hash);
    assert(storage.save(saved));
    Preferences wifi;
    wifi.begin("tb_wifi", false);
    const char privateData[] = "preserve";
    assert(wifi.putBytes("credentials", privateData, sizeof(privateData)) == sizeof(privateData));
    HistoryManager history;
    UtcLightTracker daily;
    StateManager states;
    AlertManager alerts;
    auto limits = active.plant.soilMoisture;
    history.update({SensorType::SOIL_MOISTURE, 20, 1000, true}, limits, 450000);
    history.update({SensorType::SOIL_MOISTURE, 20, 301000, true}, limits, 450000);
    assert(history.get(SensorType::SOIL_MOISTURE).belowOptimalSeconds == 300);
    assert(alerts.restore(1, 1000));
    assert(alerts.get(AlertCondition::COLD).active);
    saved.daily.day = 20000;
    saved.daily.valid = 1;
    saved.daily.luxHours = 50000;
    assert(storage.save(saved));
    Audit audit{};
    bool reset = false, noop = false;
    auto b = built("pothos", session, "B");
    assert(!ContextTransition::apply(b, session, active, history, daily, states, alerts, saved, invalidate,
                                     metadata, clockNow, &audit, reset, noop));
    assert(reset && !noop && session.generation == 2 && !session.checkpointAllowed && audit.deleted == 1 &&
           audit.events == 1);
    assert(!storage.load(saved, a.hash) && !storage.load(saved, b.hash));
    assert(history.get(SensorType::SOIL_MOISTURE).belowOptimalSeconds == 0 &&
           !alerts.get(AlertCondition::COLD).active);
    assert(saved.daily.day == 0 && saved.alertBits == 0 && saved.count == 0);
    assert(!std::strcmp(active.slug, "pothos") && session.awaitingSamples == 15);
    SensorReading old = {SensorType::SOIL_MOISTURE, 25, 1999, true};
    SensorSnapshot readings{old, old, old, old};
    session.filter(readings);
    assert(!readings.soilMoisture.valid && session.awaitingSamples == 15);
    readings.soilMoisture = {SensorType::SOIL_MOISTURE, 25, 2001, true};
    session.filter(readings);
    assert(readings.soilMoisture.valid && (session.awaitingSamples & 4) == 0);
    auto same = built("pothos", session, "same");
    assert(!ContextTransition::apply(same, session, active, history, daily, states, alerts, saved, invalidate,
                                     metadata, clockNow, &audit, reset, noop));
    assert(noop && !reset && audit.deleted == 1 && session.generation == 2);
    auto back = built("boston_fern", session, "A");
    assert(!ContextTransition::apply(back, session, active, history, daily, states, alerts, saved, invalidate,
                                     metadata, clockNow, &audit, reset, noop));
    assert(reset && session.generation == 3 && !storage.load(saved, a.hash));
    customCommand.boot = session.boot;
    customCommand.generation = session.generation;
    customCommand.revision = session.revision;
    assert(!ContextTransition::apply(customCommand, session, active, history, daily, states, alerts, saved,
                                     invalidate, metadata, clockNow, &audit, reset, noop));
    assert(reset && session.generation == 4 && session.userDefined && !std::strcmp(active.slug, "custom"));
    auto other = built("jade", session, "other");
    assert(!ContextTransition::apply(other, session, active, history, daily, states, alerts, saved,
                                     invalidate, metadata, clockNow, &audit, reset, noop));
    assert(reset && session.generation == 5 && !session.userDefined);
    auto force = built("jade", session, "force");
    force.newContext = true;
    assert(!ContextTransition::apply(force, session, active, history, daily, states, alerts, saved,
                                     invalidate, metadata, clockNow, &audit, reset, noop));
    assert(reset && session.generation == 6);
    auto invalid = built("aloe", session, "invalid");
    audit.invalidation = false;
    auto before = session.generation;
    assert(!std::strcmp(ContextTransition::apply(invalid, session, active, history, daily, states, alerts,
                                                 saved, invalidate, metadata, clockNow, &audit, reset, noop),
                        "CHECKPOINT_INVALIDATION_FAILED"));
    assert(session.generation == before && !std::strcmp(active.slug, "jade"));
    audit.invalidation = true;
    audit.metadata = false;
    assert(!std::strcmp(ContextTransition::apply(invalid, session, active, history, daily, states, alerts,
                                                 saved, invalidate, metadata, clockNow, &audit, reset, noop),
                        "CONTEXT_METADATA_FAILED"));
    assert(session.generation == before && !session.checkpointAllowed && !std::strcmp(active.slug, "jade"));
    assert(wifi.isKey("credentials"));
    // A real reboot starts the fixed fallback and sees no incompatible checkpoint.
    BotanicalProfile rebooted{};
    assert(ProfileStore().load("boston_fern", rebooted));
    assert(!storage.load(saved, a.hash));
    std::cout << "hot reset A-B-A/custom/force/checkpoint/noop/reboot passed\n";
}

void personalisationAndOwner() {
    BotanicalProfile active{};
    assert(ProfileStore().load("boston_fern", active));
    ContextCommand base{};
    assert(Catalogue::candidate("boston_fern", base));
    SessionContext session;
    assert(session.begin(0x12, active, base.hash, base.canonical));
    ContextMailbox mailbox;
    assert(mailbox.begin());
    ContextCommand update{};
    update.kind = ContextCommand::Personalise;
    update.boot = session.boot;
    update.generation = session.generation;
    update.revision = session.revision;
    update.hasName = true;
    std::strcpy(update.name, "Pepita");
    std::strcpy(update.id, "preference-1");
    assert(!mailbox.submit(update));
    assert(!std::strcmp(mailbox.submit(update), "REQUEST_ID_REUSED"));
    ContextCommand received{};
    assert(mailbox.take(received));
    assert(!std::strcmp(received.id, update.id));
    HistoryManager history;
    UtcLightTracker daily;
    StateManager states;
    AlertManager alerts;
    PersistentData saved{};
    bool reset = true, noop = false;
    Audit audit{};
    assert(!ContextTransition::apply(received, session, active, history, daily, states, alerts, saved,
                                     invalidate, metadata, clockNow, &audit, reset, noop));
    assert(!reset && !noop && session.generation == 1 && session.revision == 1 && audit.deleted == 0 &&
           audit.events == 0);
    assert(!std::strcmp(session.name, "Pepita"));
    mailbox.finish(nullptr, session.generation, session.revision);
    assert(mailbox.result().status == ContextOperation::Succeeded);
    assert(!std::strcmp(mailbox.submit(update), "REQUEST_ID_REUSED"));
    auto snapshot = MonitoringSnapshot{};
    session.describe(snapshot);
    assert(!std::strcmp(snapshot.plantName, "Pepita") && snapshot.generation == 1);
    assert(!session.personalise(update) && session.revision == 1);
    std::cout << "personalisation/mailbox passed\n";
}

int main(int argc, char** argv) {
    assert(argc == 2);
    LittleFS.setRoot(argv[1]);
    validateAll();
    ContextCommand customCommand{};
    customCases(customCommand);
    // invalid probes above modify the output candidate; recreate the accepted request.
    assert(custom(
        R"({"base_slug":"boston_fern","overrides":{"name":"Nueva planta","temperature":{"optimal_max":26}}})",
        customCommand));
    hotReset(customCommand);
    personalisationAndOwner();
}
