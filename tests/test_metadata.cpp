#include "ytdownloader/core/ErrorUtils.h"
#include "ytdownloader/core/MetadataFetcher.h"

#include <QtTest>

using namespace ytd;

namespace {

const char* kSampleJson = R"JSON({
    "id": "abc123",
    "title": "Demonstration video",
    "uploader": "Test channel",
    "extractor_key": "Youtube",
    "duration": 600,
    "is_live": false,
    "formats": [
        {
            "format_id": "313",
            "ext": "mp4",
            "height": 2160,
            "fps": 60,
            "vcodec": "avc1.640033",
            "acodec": "none",
            "filesize": 200000000,
            "tbr": 2000,
            "protocol": "https"
        },
        {
            "format_id": "271",
            "ext": "mp4",
            "height": 1440,
            "fps": 60,
            "vcodec": "avc1.640032",
            "acodec": "none",
            "filesize": 100000000,
            "tbr": 1000,
            "protocol": "https"
        },
        {
            "format_id": "137",
            "ext": "mp4",
            "height": 1080,
            "fps": 30,
            "vcodec": "avc1.640028",
            "acodec": "none",
            "filesize": 60000000,
            "tbr": 800,
            "protocol": "https"
        },
        {
            "format_id": "136",
            "ext": "mp4",
            "height": 720,
            "fps": 30,
            "vcodec": "avc1.4d401f",
            "acodec": "none",
            "filesize": 30000000,
            "tbr": 400,
            "protocol": "https"
        },
        {
            "format_id": "18",
            "ext": "mp4",
            "height": 360,
            "fps": 30,
            "vcodec": "avc1.42001e",
            "acodec": "mp4a.40.2",
            "filesize": 10000000,
            "tbr": 150,
            "protocol": "https"
        },
        {
            "format_id": "140",
            "ext": "m4a",
            "vcodec": "none",
            "acodec": "mp4a.40.2",
            "abr": 128,
            "filesize": 4000000,
            "protocol": "https"
        },
        {
            "format_id": "140-drc",
            "ext": "m4a",
            "vcodec": "none",
            "acodec": "mp4a.40.2",
            "abr": 128,
            "filesize": 4000000,
            "protocol": "https"
        },
        {
            "format_id": "sb0",
            "ext": "mhtml",
            "vcodec": "none",
            "acodec": "none",
            "protocol": "mhtml"
        }
    ]
})JSON";

const MediaFormat* findQuality(const QList<MediaFormat>& formats, const QString& quality)
{
    for (const MediaFormat& format : formats) {
        if (format.quality == quality)
            return &format;
    }
    return nullptr;
}

} // namespace

class TestMetadata : public QObject {
    Q_OBJECT
private slots:
    void parseAndBuildChoices();
    void acceptLiveStream();
    void rejectPlaylist();
    void rejectInvalidJson();
    void friendlyErrors();
};

void TestMetadata::parseAndBuildChoices()
{
    MediaInfo info;
    QString error;
    QVERIFY2(MediaInfoParser::parse(QByteArray(kSampleJson), &info, &error),
             qPrintable(error));
    QCOMPARE(info.title, QStringLiteral("Demonstration video"));
    QCOMPARE(info.uploader, QStringLiteral("Test channel"));
    QCOMPARE(info.platform, QStringLiteral("YouTube"));
    QCOMPARE(info.durationSeconds, 600.0);
    QVERIFY(!info.isPlaylist);
    QVERIFY(!info.isLive);

    const QList<MediaFormat> formats = MediaInfoParser::buildFormatChoices(
        info, QByteArray(kSampleJson), info.durationSeconds);
    QCOMPARE(formats.size(), 8);
    QCOMPARE(formats.first().quality, QStringLiteral("Best available"));
    QCOMPARE(formats.first().extension, QStringLiteral("Auto"));
    QVERIFY(formats.first().requiresFfmpeg);

    const MediaFormat* p4k = findQuality(formats, QStringLiteral("4K (2160p)"));
    QVERIFY(p4k != nullptr);
    QVERIFY(p4k->selector.contains(QStringLiteral("313+140")));
    QVERIFY(p4k->requiresFfmpeg);
    QCOMPARE(p4k->approxBytes, 204000000LL);

    const MediaFormat* p1440 = findQuality(formats, QStringLiteral("1440p (2K)"));
    QVERIFY(p1440 != nullptr);
    QVERIFY(p1440->selector.contains(QStringLiteral("271+140")));
    QCOMPARE(p1440->approxBytes, 104000000LL);

    const MediaFormat* p1080 = findQuality(formats, QStringLiteral("1080p (Full HD)"));
    QVERIFY(p1080 != nullptr);
    QCOMPARE(p1080->extension, QStringLiteral("MP4"));
    QVERIFY(p1080->selector.contains(QStringLiteral("137+140")));
    QVERIFY(p1080->requiresFfmpeg);
    QCOMPARE(p1080->approxBytes, 64000000LL);

    const MediaFormat* p720 = findQuality(formats, QStringLiteral("720p (HD)"));
    QVERIFY(p720 != nullptr);
    QCOMPARE(p720->approxBytes, 34000000LL);

    const MediaFormat* p360 = findQuality(formats, QStringLiteral("360p"));
    QVERIFY(p360 != nullptr);
    QCOMPARE(p360->selector, QStringLiteral("18"));
    QVERIFY(!p360->requiresFfmpeg);

    const MediaFormat* m4a = findQuality(formats, QStringLiteral("Best audio quality"));
    QVERIFY(m4a != nullptr);
    QVERIFY(m4a->audioOnly);
    QVERIFY(m4a->convertAudio);
    QCOMPARE(m4a->audioFormat, QStringLiteral("m4a"));
    QCOMPARE(m4a->approxBytes, 4000000LL);

    const MediaFormat* mp3 = findQuality(formats, QStringLiteral("192 kb/s"));
    QVERIFY(mp3 != nullptr);
    QVERIFY(mp3->audioOnly);
    QCOMPARE(mp3->audioFormat, QStringLiteral("mp3"));
}

void TestMetadata::rejectPlaylist()
{
    MediaInfo info;
    QString error;
    QVERIFY(!MediaInfoParser::parse(
        QByteArrayLiteral("{\"_type\":\"playlist\",\"entries\":[{\"id\":\"x\"}]}"),
        &info, &error));
    QVERIFY(error.contains(QStringLiteral("Playlist"), Qt::CaseInsensitive));
}

void TestMetadata::acceptLiveStream()
{
    const QByteArray liveJson = QByteArrayLiteral(
        "{\"title\":\"Live channel\",\"extractor_key\":\"TwitchStream\","
        "\"is_live\":true,\"formats\":["
        "{\"format_id\":\"1080p60\",\"ext\":\"mp4\",\"height\":1080,\"fps\":60,"
        "\"vcodec\":\"avc1\",\"acodec\":\"mp4a\",\"protocol\":\"m3u8_native\"},"
        "{\"format_id\":\"audio_only\",\"ext\":\"mp4\",\"vcodec\":\"none\","
        "\"acodec\":\"mp4a\",\"abr\":160,\"protocol\":\"m3u8_native\"}]}");

    MediaInfo info;
    QString error;
    QVERIFY2(MediaInfoParser::parse(liveJson, &info, &error), qPrintable(error));
    QVERIFY(info.isLive);
    QCOMPARE(info.platform, QStringLiteral("Twitch"));
    QCOMPARE(info.title, QStringLiteral("Live channel"));

    const QList<MediaFormat> formats = MediaInfoParser::buildFormatChoices(
        info, liveJson, 0.0);
    QCOMPARE(formats.size(), 2);
    QCOMPARE(formats.first().quality, QStringLiteral("Live stream (best available)"));
    QCOMPARE(formats.first().extension, QStringLiteral("LIVE"));
    QVERIFY(formats.first().note.contains(QStringLiteral("live"), Qt::CaseInsensitive));
    const MediaFormat* p1080 = findQuality(formats, QStringLiteral("1080p (Full HD)"));
    QVERIFY(p1080 != nullptr);
    QCOMPARE(p1080->selector, QStringLiteral("1080p60"));
    QVERIFY(!p1080->requiresFfmpeg);
    QVERIFY(findQuality(formats, QStringLiteral("Best audio quality")) == nullptr);
}

void TestMetadata::rejectInvalidJson()
{
    MediaInfo info;
    QString error;
    QVERIFY(!MediaInfoParser::parse(QByteArrayLiteral("not json"), &info, &error));
    QVERIFY(!error.isEmpty());

    QVERIFY(!MediaInfoParser::parse(
        QByteArrayLiteral("{\"title\":\"No formats\",\"formats\":[]}"),
        &info, &error));
    QVERIFY(!error.isEmpty());
}

void TestMetadata::friendlyErrors()
{
    const QString privateError = ErrorUtils::friendlyYtDlpError(
        QStringLiteral("ERROR: [youtube] abc: Private video. Sign in if you've been granted access"));
    QVERIFY(privateError.contains(QStringLiteral("private"), Qt::CaseInsensitive));

    const QString unavailable = ErrorUtils::friendlyYtDlpError(
        QStringLiteral("ERROR: [youtube] abc: Video unavailable"));
    QVERIFY(unavailable.contains(QStringLiteral("unavailable"), Qt::CaseInsensitive));

    const QString unknown = ErrorUtils::friendlyYtDlpError(
        QStringLiteral("ERROR: something unexpected"));
    QVERIFY(unknown.contains(QStringLiteral("failed"), Qt::CaseInsensitive));

    const QString offline = ErrorUtils::friendlyYtDlpError(
        QStringLiteral("ERROR: [twitch:stream] channel: The channel is not currently live"));
    QVERIFY(offline.contains(QStringLiteral("offline"), Qt::CaseInsensitive));

    QCOMPARE(ErrorUtils::lastMeaningfulLine(QStringLiteral("line 1\n\nline 2\n")),
             QStringLiteral("line 2"));
}

QTEST_GUILESS_MAIN(TestMetadata)
#include "test_metadata.moc"
