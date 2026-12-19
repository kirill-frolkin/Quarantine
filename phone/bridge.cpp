#include <QCoreApplication>
#include <QFile>
#include <QTcpServer>
#include <QTcpSocket>
#include <QWebSocketServer>
#include <QWebSocket>
using namespace std;

// Страница и передача изображения используют один порт.
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTcpServer http;
    QWebSocketServer web("Demo", QWebSocketServer::NonSecureMode);
    const QByteArray token = qgetenv("DEMO_TOKEN");
    if (token.size() < 24) return 1;
    QObject::connect(&http, &QTcpServer::newConnection, [&] {
        QTcpSocket *client = http.nextPendingConnection();
        QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
        QObject::connect(client, &QTcpSocket::readyRead, client, [&, client] {
            QByteArray request = client->peek(16384);
            if (!request.contains("\r\n\r\n")) {
                if (request.size() == 16384) client->abort();
                return;
            }
            QByteArray path = request.split(' ').value(1).split('?').first();
            client->disconnect(SIGNAL(readyRead()));
            if (path == "/") path = "/index.html";
            if (path == "/healthz") {
                client->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nOK");
                client->disconnectFromHost();
                return;
            }
            if (path == "/" + token && request.toLower().contains("upgrade: websocket")) {
                web.handleConnection(client);
                return;
            }
            QFile file("/viewer" + QString::fromUtf8(path));
            if (path.contains("..") || !path.startsWith('/') || !file.open(QIODevice::ReadOnly)) {
                client->write("HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n");
            } else {
                QByteArray mime = "application/octet-stream";
                if (path.endsWith(".html")) mime = "text/html; charset=utf-8";
                if (path.endsWith(".js")) mime = "application/javascript";
                if (path.endsWith(".css")) mime = "text/css";
                if (path.endsWith(".svg")) mime = "image/svg+xml";
                client->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: " + mime + "\r\n\r\n");
                client->write(file.readAll());
            }
            client->disconnectFromHost();
        });
    });
    QObject::connect(&web, &QWebSocketServer::newConnection, [&] {
        auto *browser = web.nextPendingConnection();
        auto *screen = new QTcpSocket(browser);
        QObject::connect(browser, &QWebSocket::disconnected, browser, &QObject::deleteLater);
        QObject::connect(browser, &QWebSocket::binaryMessageReceived, screen,
                         [screen](const QByteArray &data) { screen->write(data); });
        QObject::connect(screen, &QTcpSocket::readyRead, browser,
                         [=] { browser->sendBinaryMessage(screen->readAll()); });
        QObject::connect(screen, &QTcpSocket::disconnected, browser, [browser] { browser->close(); });
        screen->connectToHost("127.0.0.1", 5900);
    });
    quint16 port = qEnvironmentVariable("PORT", "8080").toUShort();
    if (!port || !http.listen(QHostAddress::AnyIPv4, port)) return 1;
    return app.exec();
}
