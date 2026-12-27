#pragma once
#include <pxs/devicemanager/OscQueryView.h>

#include <QTcpServer>
#include <QTcpSocket>
#include <QElapsedTimer>

// Exercise the real HTTP client and every connected workspace view in the GUI event loop.
inline int runNamespaceTest(QApplication &app, pxs::devices::Devices &devices, pxs::scenario::Scenario &show, QWidget &workspace)
{
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost)) return 77;
    QByteArray tree = R"({"FULL_PATH":"/","CONTENTS":{)";
    for (int i = 0; i < 20000; ++i) {
        if (i) tree += ',';
        const auto key = QByteArray::number(i);
        tree += "\"" + key + R"(":{"FULL_PATH":"/)" + key + R"(","ACCESS":3,"TYPE":"f","VALUE":[1]})";
    }
    tree += "}}";
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
        auto *socket = server.nextPendingConnection();
        QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, &tree] {
            if (!socket->peek(8192).contains("\r\n\r\n")) return;
            const auto request = socket->readAll();
            const auto body = request.contains("HOST_INFO") ? QByteArray(R"({"NAME":"Load test","OSC_PORT":9001,"EXTENSIONS":{}})")
                : request.contains("?VALUE") ? QByteArray(R"({"VALUE":[1]})") : tree;
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
        });
    });
    QElapsedTimer elapsed;
    elapsed.start();
    QTimer heartbeat;
    qint64 last = 0, longest = 0, loaded = -1;
    const auto id = devices.addOscQuery("127.0.0.1", server.serverPort());
    QObject::connect(&heartbeat, &QTimer::timeout, &server, [&] {
        const auto now = elapsed.elapsed();
        longest = qMax(longest, now - last);
        last = now;
        double value = 0;
        if (loaded < 0 && devices.value(id, "/19999", &value) && value == 1) loaded = now;
        if ((loaded >= 0 && now - loaded >= 500) || now > 15000) {
            qInfo() << "20000 OSCQuery paths, ready (ms)" << loaded << "longest GUI interval (ms)" << longest;
            heartbeat.stop();
            auto *view = workspace.findChild<pxs::devicemanager::OscQueryView *>("scopeOscQuery");
            auto *treeView = view ? view->findChild<QTreeWidget *>() : nullptr;
            auto *name = workspace.findChild<QLineEdit *>("captureName");
            auto *save = workspace.findChild<QPushButton *>("capturePreset");
            auto *create = workspace.findChild<QPushButton *>("fromPreset");
            auto *tabs = workspace.findChild<QStackedWidget *>("composition");
            if (loaded < 0 || longest >= 2000 || !treeView || !name || !save || !create || !tabs)
                return app.exit(1);
            auto *model = treeView->model();
            if (model->rowCount() != 128 || !model->setData(model->index(0, 0), Qt::Checked, Qt::CheckStateRole))
                return app.exit(2);
            auto *filter = view->findChild<QLineEdit *>("search");
            auto *select = workspace.findChild<QPushButton *>("selectFiltered");
            auto *mode = workspace.findChild<QComboBox *>("scopeMode");
            if (!filter || !select || !mode) return app.exit(5);
            filter->setText("/19999");
            const auto waitForRows = [&](int expected) {
                QElapsedTimer timer;
                timer.start();
                while (model->rowCount() != expected && timer.elapsed() < 1500)
                    QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 25);
                return model->rowCount() == expected;
            };
            if (!waitForRows(1) || model->index(0, 0).data(Qt::UserRole) != "/19999") return app.exit(6);
            select->click();
            if (model->index(0, 0).data(Qt::CheckStateRole).toInt() != Qt::Checked) return app.exit(10);
            filter->clear();
            if (!waitForRows(128) || model->index(0, 0).data(Qt::CheckStateRole).toInt() != Qt::Checked)
                return app.exit(11);
            mode->setCurrentIndex(int(pxs::scenario::Preset::Scope::Empty));
            name->setText("Blank");
            save->click();
            if (show.presets().size() != 1 || !show.presets().first().entries.isEmpty() || create->isEnabled())
                return app.exit(7);
            mode->setCurrentIndex(int(pxs::scenario::Preset::Scope::Custom));
            name->setText("First look");
            save->click(); // saved once the device has said its values
            QElapsedTimer capture;
            capture.start();
            while (show.presets().size() < 2 && capture.elapsed() < 5000) QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
            const auto presets = show.presets();
            if (presets.size() != 2 || presets.last().entries.size() != 2 ||
                presets.last().entries.first().value != 1 || presets.last().entries.first().target.device != id)
                return app.exit(3);
            auto *append = workspace.findChild<QPushButton *>("appendPresetCue");
            if (!append || !append->isEnabled()) return app.exit(8);
            append->click();
            auto &seq = show.sequencer();
            if (!show.timelines().empty() || seq.current() < 0 || seq.sequence(seq.current()).steps.size() != 1
                || seq.sequence(seq.current()).steps.front().preset != 2 || !seq.go()) return app.exit(9);
            create->click();
            const auto *timeline = show.animation(show.currentTimeline());
            if (!timeline || timeline->tracks.size() != 2 || timeline->tracks.front().keys.size() != 1 ||
                timeline->tracks.front().keys.front().v != 1 || timeline->tracks.front().keys.front().t != 0 ||
                tabs->isHidden() || tabs->currentIndex() != 0) return app.exit(4);
            app.exit(0);
        }
    });
    heartbeat.start(10);
    return app.exec();
}
