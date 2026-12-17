#pragma once

#include <QTcpServer>
#include <QTcpSocket>
#include <QElapsedTimer>

// Exercise the real HTTP client and every connected workspace view in the GUI event loop.
inline int runNamespaceTest(QApplication &app, pxs::devices::Devices &devices)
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
            const auto body = socket->readAll().contains("HOST_INFO")
                ? QByteArray(R"({"NAME":"Load test","OSC_PORT":9001,"EXTENSIONS":{}})") : tree;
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
            app.exit(loaded >= 0 && longest < 2000 ? 0 : 1);
        }
    });
    heartbeat.start(10);
    return app.exec();
}
