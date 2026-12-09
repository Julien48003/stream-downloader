#include "ytdownloader/core/DownloadEngine.h"
#include "ytdownloader/core/HttpDownloadEngine.h"
#include "ytdownloader/core/Types.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <memory>

using namespace ytd;

namespace {

class TestHttpServer : public QObject {
public:
    TestHttpServer(const QByteArray& payload, int status = 200)
        : m_payload(payload)
        , m_status(status)
    {
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* socket = m_server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                    handleRequest(socket);
                });
                connect(socket, &QTcpSocket::disconnected,
                        socket, &QObject::deleteLater);
                connect(socket, &QObject::destroyed, this, [this, socket] {
                    m_buffers.remove(socket);
                    m_handled.remove(socket);
                });
            }
        });
    }

    bool start()
    {
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    QString url() const
    {
        return QStringLiteral("http://127.0.0.1:%1/video.mp4").arg(m_server.serverPort());
    }

    int requestCount = 0;
    QStringList rangeHeaders;

private:
    void handleRequest(QTcpSocket* socket)
    {
        QByteArray& buffer = m_buffers[socket];
        buffer.append(socket->readAll());
        if (m_handled.contains(socket))
            return;
        if (!buffer.contains("\r\n\r\n"))
            return;

        m_handled.insert(socket);
        ++requestCount;

        const QList<QByteArray> lines = buffer.split('\n');
        QString range;
        for (QByteArray line : lines) {
            line = line.trimmed();
            if (line.toLower().startsWith("range:")) {
                range = QString::fromLatin1(line.mid(6)).trimmed();
                break;
            }
        }
        if (!range.isEmpty())
            rangeHeaders.append(range);

        if (m_status != 200) {
            const QByteArray body = "not found";
            QByteArray response = "HTTP/1.1 404 Not Found\r\n";
            response += "Content-Type: text/plain\r\n";
            response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
            response += "Connection: close\r\n\r\n";
            response += body;
            socket->write(response);
            socket->disconnectFromHost();
            return;
        }

        qint64 startOffset = 0;
        static const QRegularExpression rangeExpression(
            QStringLiteral("^bytes=(\\d+)-"));
        const QRegularExpressionMatch match = rangeExpression.match(range);
        if (match.hasMatch())
            startOffset = match.captured(1).toLongLong();

        if (startOffset >= m_payload.size()) {
            QByteArray response = "HTTP/1.1 416 Range Not Satisfiable\r\n";
            response += "Content-Range: bytes */" + QByteArray::number(m_payload.size()) + "\r\n";
            response += "Content-Length: 0\r\nConnection: close\r\n\r\n";
            socket->write(response);
            socket->disconnectFromHost();
            return;
        }

        const qint64 remaining = m_payload.size() - startOffset;
        const bool partial = startOffset > 0;
        QByteArray response = partial
            ? "HTTP/1.1 206 Partial Content\r\n"
            : "HTTP/1.1 200 OK\r\n";
        response += "Content-Type: video/mp4\r\n";
        response += "Accept-Ranges: bytes\r\n";
        response += "Content-Length: " + QByteArray::number(remaining) + "\r\n";
        if (partial) {
            response += "Content-Range: bytes "
                + QByteArray::number(startOffset) + "-"
                + QByteArray::number(m_payload.size() - 1) + "/"
                + QByteArray::number(m_payload.size()) + "\r\n";
        }
        response += "Connection: close\r\n\r\n";
        socket->write(response);
        socket->flush();

        auto position = std::make_shared<qint64>(startOffset);
        auto* timer = new QTimer(socket);
        timer->setInterval(2);
        connect(timer, &QTimer::timeout, socket, [this, socket, position, timer] {
            if (!socket || socket->state() != QAbstractSocket::ConnectedState) {
                timer->stop();
                timer->deleteLater();
                return;
            }
            const qint64 remainingBytes = m_payload.size() - *position;
            if (remainingBytes <= 0) {
                timer->stop();
                timer->deleteLater();
                socket->disconnectFromHost();
                return;
            }
            const int chunk = static_cast<int>(qMin<qint64>(16384, remainingBytes));
            socket->write(m_payload.constData() + *position, chunk);
            *position += chunk;
            socket->flush();
        });
        timer->start();
    }

    QTcpServer m_server;
    QByteArray m_payload;
    int m_status = 200;
    QHash<QTcpSocket*, QByteArray> m_buffers;
    QSet<QTcpSocket*> m_handled;
};

QByteArray makePayload(int size)
{
    QByteArray payload;
    payload.resize(size);
    for (int index = 0; index < size; ++index)
        payload[index] = static_cast<char>((index * 31 + 7) % 251);
    return payload;
}

DownloadRequest makeRequest(const QString& url, const QString& target, const QString& temp)
{
    DownloadRequest request;
    request.kind = TaskKind::DirectHttp;
    request.url = url;
    request.title = QStringLiteral("video");
    request.targetDirectory = target;
    request.tempDirectory = temp;
    request.directFileName = QStringLiteral("video.mp4");
    return request;
}

} // namespace

class TestHttpEngine : public QObject {
    Q_OBJECT
private slots:
    void downloadsFile();
    void pausesAndResumesWithRange();
    void reportsHttpError();
};

void TestHttpEngine::downloadsFile()
{
    const QByteArray payload = makePayload(512 * 1024);
    TestHttpServer server(payload);
    QVERIFY(server.start());

    QTemporaryDir target;
    QTemporaryDir temp;
    QVERIFY(target.isValid());
    QVERIFY(temp.isValid());

    HttpDownloadEngine engine(makeRequest(server.url(), target.path(), temp.path()));
    QSignalSpy finished(&engine, &DownloadEngine::finished);
    QSignalSpy failed(&engine, &DownloadEngine::failed);

    engine.start();
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() == 1 || failed.count() == 1, 10000);
    QCOMPARE(failed.count(), 0);
    QCOMPARE(finished.count(), 1);

    const QString path = finished.first().at(0).toString();
    QVERIFY(QFileInfo::exists(path));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), payload);
    QCOMPARE(QFileInfo(path).size(), payload.size());
    QCOMPARE(server.requestCount, 1);
}

void TestHttpEngine::pausesAndResumesWithRange()
{
    const QByteArray payload = makePayload(1024 * 1024);
    TestHttpServer server(payload);
    QVERIFY(server.start());

    QTemporaryDir target;
    QTemporaryDir temp;
    QVERIFY(target.isValid());
    QVERIFY(temp.isValid());

    const DownloadRequest request = makeRequest(server.url(), target.path(), temp.path());

    {
        HttpDownloadEngine engine(request);
        QSignalSpy paused(&engine, &DownloadEngine::paused);
        QSignalSpy finished(&engine, &DownloadEngine::finished);
        bool requestedPause = false;
        connect(&engine, &DownloadEngine::progress, &engine,
                [&engine, &requestedPause](qint64 received, qint64, double) {
            if (!requestedPause && received >= 128 * 1024) {
                requestedPause = true;
                engine.pause();
            }
        });

        engine.start();
        QTRY_COMPARE_WITH_TIMEOUT(paused.count(), 1, 8000);
        QCOMPARE(finished.count(), 0);
        QVERIFY(requestedPause);
    }

    const QString partPath = QDir(temp.path()).filePath(QStringLiteral("download.part"));
    QVERIFY(QFileInfo::exists(partPath));
    const qint64 partialSize = QFileInfo(partPath).size();
    QVERIFY(partialSize > 0);
    QVERIFY(partialSize < payload.size());

    HttpDownloadEngine resumed(request);
    QSignalSpy finished(&resumed, &DownloadEngine::finished);
    QSignalSpy failed(&resumed, &DownloadEngine::failed);
    resumed.start();
    QTRY_VERIFY_WITH_TIMEOUT(finished.count() == 1 || failed.count() == 1, 10000);
    QCOMPARE(failed.count(), 0);

    const QString path = finished.first().at(0).toString();
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), payload);
    QVERIFY(!server.rangeHeaders.isEmpty());
    QVERIFY(server.rangeHeaders.first().startsWith(QStringLiteral("bytes=")));
}

void TestHttpEngine::reportsHttpError()
{
    const QByteArray payload("not found");
    TestHttpServer server(payload, 404);
    QVERIFY(server.start());

    QTemporaryDir target;
    QTemporaryDir temp;
    QVERIFY(target.isValid());
    QVERIFY(temp.isValid());

    HttpDownloadEngine engine(makeRequest(server.url(), target.path(), temp.path()));
    QSignalSpy failed(&engine, &DownloadEngine::failed);
    QSignalSpy finished(&engine, &DownloadEngine::finished);

    engine.start();
    QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 8000);
    QCOMPARE(finished.count(), 0);
    const QString message = failed.first().at(0).toString();
    QVERIFY(message.contains(QStringLiteral("404"))
            || message.contains(QStringLiteral("introuvable"), Qt::CaseInsensitive));
}

QTEST_GUILESS_MAIN(TestHttpEngine)
#include "test_http_engine.moc"
