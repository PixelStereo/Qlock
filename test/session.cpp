#include <pxs/LoopPump.h>
#include <pxs/Scenario.h>

#include <QCoreApplication>
#include <QJsonArray>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    using namespace pxs;
    using namespace pxs::scenario;
    core::net::Loop loop;
    LoopPump pump(loop);
    devices::Devices devices(loop, "Qlock test");
    devicemanager::Context context(devices, "Qlock test");
    Scenario scenario(context);
    scenario.setPresets({{"First", Preset::Scope::Empty, {}}, {"Second", Preset::Scope::Empty, {}}});
    auto old = scenario.toJson();
    old.remove("version");
    if (scenario.fromJson(old)) return 18;
    scenario.setOutputsEnabled(true);
    if (!scenario.fromJson(scenario.toJson()) || scenario.outputsEnabled()) return 10;
    auto choices = scenario.presets();
    choices.swapItemsAt(0, 1);
    scenario.setPresets(choices);
    if (scenario.presetName(1) != "First" || scenario.presetName(2) != "Second") return 11;
    const auto saved = scenario.toJson();
    auto invalid = saved;
    auto rows = saved["presets"].toArray();
    rows[1] = rows.at(0);
    invalid["presets"] = rows;
    bool prepared = false;
    if (scenario.fromJson(invalid, [&] { prepared = true; return true; })
        || prepared || scenario.toJson() != saved) return 12;
    if (!scenario.fromJson(saved) || scenario.presetName(1) != "First") return 13;
    choices.removeLast();
    scenario.setPresets(choices);
    if (!scenario.fromJson(scenario.toJson())) return 14;
    choices.append(Preset{"Third", Preset::Scope::Empty, {}});
    scenario.setPresets(choices);
    if (scenario.hasPreset(1) || scenario.recallPreset(1, {}, {}) || scenario.presetName(3) != "Third") return 15;
    const auto a = scenario.addTimeline("A");
    const auto b = scenario.addTimeline("B");
    scenario.setTriggers({{.name = "A to B", .timeline = b, .completed = a},
                          {.name = "B to A", .timeline = a, .completed = b}});
    if (!scenario.triggers().isEmpty()) return 16;
    scenario.setTriggers({{.name = "Loop", .source = {1, "/loop"}, .target = {1, "/loop"}}});
    if (!scenario.triggers().isEmpty()) return 17;
    auto timeline = *scenario.animation(a);
    timeline.duration = 0.06;
    scenario.setAnimation(a, timeline);
    scenario.setTriggers({{.name = "Sensor → A", .source = {1, "/presence"}, .timeline = a},
                          {.name = "A ends → B", .timeline = b, .completed = a}});
    scenario.setRulePosition(0, {120, 40});
    scenario.setTimelinePosition(a, {100, 160});
    scenario.startRecording();
    scenario.simulate({1, "/presence"}, 0);
    QTimer::singleShot(35, &app, [&] { scenario.simulate({1, "/presence"}, 1); });
    QTimer::singleShot(155, &app, [&] {
        scenario.stopRecording();
        const auto snapshot = scenario.toJson();
        if (scenario.recordedSamples() != 2 || !scenario.fromJson(snapshot) || scenario.toJson() != snapshot) {
            app.exit(1);
            return;
        }
        scenario.replaySession();
    });
    QTimer::singleShot(375, &app, [&] {
        const auto &runs = scenario.runs();
        const bool passed = !scenario.outputsEnabled() && !scenario.replaying() && runs.size() == 2
            && runs[0].timeline == a && runs[0].completed && runs[1].timeline == b
            && runs[0].start >= 0.17 && runs[1].start > runs[0].start;
        app.exit(passed ? 0 : 1);
    });
    return app.exec();
}
