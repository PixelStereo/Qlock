#include <pxs/LoopPump.h>
#include <pxs/Scenario.h>

#include <QCoreApplication>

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
    const auto a = scenario.addTimeline("A");
    const auto b = scenario.addTimeline("B");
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
        const bool passed = scenario.simulation() && !scenario.replaying() && runs.size() == 2
            && runs[0].timeline == a && runs[0].completed && runs[1].timeline == b
            && runs[0].start >= 0.17 && runs[1].start > runs[0].start;
        app.exit(passed ? 0 : 1);
    });
    return app.exec();
}
