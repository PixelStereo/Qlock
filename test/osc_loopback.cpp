#include <pxs/LoopPump.h>
#include <pxs/Scenario.h>

#include <QCoreApplication>
#include <QNetworkDatagram>
#include <QUdpSocket>

#include <iostream>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QUdpSocket sink, inputReservation, source;
    if (!sink.bind(QHostAddress::LocalHost, 0) || !inputReservation.bind(QHostAddress::LocalHost, 0)) {
        std::cerr << "UDP loopback unavailable: " << sink.errorString().toStdString() << ' '
                  << inputReservation.errorString().toStdString() << '\n';
        return 77;
    }
    const auto inputPort = inputReservation.localPort();
    inputReservation.close();

    pxs::core::net::Loop network;
    pxs::LoopPump pump(network);
    pxs::devices::Devices devices(network, "Qlock test");
    pxs::devicemanager::Context context(devices, "Qlock test");
    pxs::scenario::Scenario show(context);
    using namespace pxs::devices;
    const auto input = devices.addEndpoint({.name = "Sensor", .host = "127.0.0.1", .port = inputPort});
    const auto output = devices.addEndpoint({.name = "Monitor", .host = "127.0.0.1", .port = sink.localPort()});
    const auto sensor = devices.add(Device{.name = "Sensor", .addresses = {{"/presence"}},
                                          .patches = {{input, Direction::In}}});
    const auto stage = devices.add(Device{.name = "Stage", .addresses = {{"/out"}},
                                         .patches = {{output, Direction::Out}}});
    const auto id = show.addTimeline("Accueil");
    auto definition = *show.animation(id);
    definition.loop = pxs::core::timeline::Loop::Loop;
    definition.repeat = 3;
    definition.duration = 0.06;
    auto &track = definition.tracks.emplace_back();
    track.holder = stage;
    track.path = "/out";
    track.mode = pxs::core::animation::Mode::Events;
    auto &key = track.keys.emplace_back();
    key.t = 0.02;
    key.v = 0.5;
    show.setAnimation(id, definition);
    show.saveVariable({.name = "Presence", .source = {sensor, "/presence"}, .mapping = true,
                       .inputHigh = 2, .outputHigh = 1.5});
    const pxs::scenario::Address variable{pxs::scenario::VariableHolder, QString::number(show.variables().first().id)};
    show.setTriggers({{.name = "Welcome", .source = variable, .timeline = id}});
    show.startRecording();

    const auto presence = QByteArray::fromHex("2f70726573656e63650000002c6600003f800000");
    const auto absence = QByteArray::fromHex("2f70726573656e63650000002c66000000000000");
    const auto expected = QByteArray::fromHex("2f6f7574000000002c6600003f000000");
    int packets = 0;
    QObject::connect(&sink, &QUdpSocket::readyRead, &app, [&] {
        while (sink.hasPendingDatagrams())
            packets += sink.receiveDatagram().data() == expected;
    });
    QTimer::singleShot(50, &app, [&] {
        if (source.writeDatagram(presence, QHostAddress::LocalHost, inputPort) != presence.size())
            app.exit(1);
    });
    QTimer::singleShot(300, &app, [&] {
        show.stopRecording();
        if (show.recordedSamples() != 1 || packets != 0 || show.value(variable) != 0.75) { app.exit(1); return; }
        show.setOutputsEnabled(true); // stops nothing and forgets nothing: the sensor goes down before it can trigger again
        if (source.writeDatagram(absence, QHostAddress::LocalHost, inputPort) != absence.size())
            app.exit(1);
    });
    QTimer::singleShot(500, &app, [&] { // past the rule's 300 ms between two launches
        if (source.writeDatagram(presence, QHostAddress::LocalHost, inputPort) != presence.size())
            app.exit(1);
    });
    QTimer::singleShot(1050, &app, [&] {
        const auto *state = show.animation(id);
        const bool finished = show.value(variable) == 0.75 && !show.runs().isEmpty() && show.runs().last().end > show.runs().last().start
            && state->state == pxs::core::timeline::State::Stopped && show.runs().last().passes == 3;
        if (packets != 3 || !finished) {
            std::cerr << "Expected one OSC event per pass across three passes; packets=" << packets
                      << ", pass=" << state->pass() << ", runs=" << show.runs().size() << '\n';
        }
        app.exit(packets == 3 && finished ? 0 : 1);
    });
    return app.exec();
}
