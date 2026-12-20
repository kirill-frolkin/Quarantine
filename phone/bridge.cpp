#include <QVariant>
#include <QProcess>
#include <QTemporaryDir>
#include <memory>
#include <QProcessEnvironment>
#include <QTimer>
#include <QCoreApplication>
#include <QFile>
#include <QTcpServer>
#include <QTcpSocket>
#include <QWebSocketServer>
#include <QWebSocket>
using namespace std;

// Страница и обмен данными используют один порт.
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTcpServer http;
    QWebSocketServer web("Demo", QWebSocketServer::NonSecureMode);
    const QByteArray token = qgetenv("DEMO_TOKEN");
    qunsetenv("DEMO_TOKEN");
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
            if (path != "/index.html" && path != "/app.js" && path != "/style.css") path = "/missing";
            QFile file("/viewer" + QString::fromUtf8(path));
            if (path.contains("..") || !path.startsWith('/') || !file.open(QIODevice::ReadOnly)) {
                client->write("HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n");
            } else {
                QByteArray mime = "application/octet-stream";
                if (path.endsWith(".html")) mime = "text/html; charset=utf-8";
                if (path.endsWith(".js")) mime = "application/javascript";
                if (path.endsWith(".css")) mime = "text/css";
                if (path.endsWith(".svg")) mime = "image/svg+xml";
                client->write("HTTP/1.1 200 OK\r\nCache-Control: no-store\r\nConnection: close\r\nContent-Type: " + mime + "\r\n\r\n");
                client->write(file.readAll());
            }
            client->disconnectFromHost();
        });
    });
    int active = 0;
    QObject::connect(&web, &QWebSocketServer::newConnection, [&] {
        auto *browser = web.nextPendingConnection();
        QObject::connect(browser, &QWebSocket::disconnected, browser, &QObject::deleteLater);
        auto folder = make_shared<QTemporaryDir>();
        if (active >= 8 || !folder->isValid()) {
            browser->close(QWebSocketProtocol::CloseCodePolicyViolated,"busy");
            return;
        }
        ++active;
        auto *session = new QProcess(&app);
        session->setWorkingDirectory(folder->path());
        session->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        // 384 КБ после кодирования в Base64 занимают 512 КБ плюс поля JSON.
        browser->setMaxAllowedIncomingMessageSize(530 * 1024);
        QObject::connect(browser, &QWebSocket::disconnected, session, &QProcess::kill);
        QObject::connect(session, QOverload<int,QProcess::ExitStatus>::of(&QProcess::finished),
                         &app, [session,folder,&active] {
            --active;
            session->deleteLater();
        });
        QObject::connect(session, QOverload<int,QProcess::ExitStatus>::of(&QProcess::finished),
                         browser, [browser] { browser->close(); });
        QObject::connect(browser, &QWebSocket::textMessageReceived, session, [=](const QString &text) {
            if (browser->property("pending").toBool() || text.contains('\n')) {
                browser->close();
                return;
            }
            browser->setProperty("pending",true);
            session->write(text.toUtf8() + '\n');
        });
        QObject::connect(session, &QProcess::readyReadStandardOutput, browser, [=] {
            while (session->canReadLine()) {
                browser->setProperty("pending",false);
                browser->sendTextMessage(QString::fromUtf8(session->readLine()));
            }
        });
        session->start("/usr/local/bin/session",QStringList{});
    });
    quint16 port = qEnvironmentVariable("PORT", "8080").toUShort();
    if (!port || !http.listen(QHostAddress::AnyIPv4, port)) return 1;
    return app.exec();
}
