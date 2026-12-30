#include "app/MappingDocument.h"
#include "model/MediaTime.h"
#include "storage/MappingFile.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <unistd.h>

using namespace varnamala;

namespace {

bool put(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QVector<Akshara> examples()
{
    return {{"Vokale", "अ", "a", Segment{0, 123}},
            {"Konsonanten", "ज्ञ", "jña", std::nullopt},
            {"Vokale", "आ", "ā", Segment{123, 350}},
            {"Konsonanten", "क", "ka", Segment{300, 600}}};
}

} // namespace

class TestMapping : public QObject
{
    Q_OBJECT

private slots:
    void times()
    {
        QCOMPARE(MediaTime::format(0), QString("00:00.000"));
        QCOMPARE(MediaTime::format(691289), QString("11:31.289"));
        for (qint64 ms : {0, 1, 999, 60000, 691289, 6000000, 86400001}) {
            const auto time = MediaTime::parse(MediaTime::format(ms));
            QVERIFY(time);
            QCOMPARE(*time, ms);
        }
        const auto maxTime = std::numeric_limits<qint64>::max();
        QCOMPARE(MediaTime::parse(MediaTime::format(maxTime)).value_or(-1), maxTime);
        for (const auto *invalid : {"999999999999999:59.999", "00:00.001\n", "", "-1:00.000", "00:60.000", "00:02.03",
                                    "01:02.3333", "00:02,012", "abc", "05:10x000"})
            QVERIFY(!MediaTime::parse(invalid));
    }

    void groupingAndIntervals()
    {
        const Mapping mapping{"/test.webm", examples()};
        QCOMPARE(mapping.validateStructure(), QString());
        QVERIFY(!mapping.validateDuration(0).isEmpty());
        QCOMPARE(mapping.validateDuration(600), QString());
        const auto shortVideo = mapping.validateDuration(200);
        QVERIFY(shortVideo.contains("आ") && shortVideo.contains("क"));
        QVERIFY(!shortVideo.contains("ज्ञ"));
        const auto groups = mapping.groups();
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups[0].name, QString("Vokale"));
        QCOMPARE(groups[0].indices, QVector<int>({0, 2}));
        QCOMPARE(groups[1].indices, QVector<int>({1, 3}));
        QCOMPARE(mapping.overlaps({123, 300}, 2), QStringList());
        QCOMPARE(mapping.overlaps({123, 350}, 2), QStringList({"क"}));
        QCOMPARE(mapping.overlaps({122, 301}), QStringList({"अ", "आ", "क"}));
        QCOMPARE(mapping.overlaps({600, 900}), QStringList());
    }

    void canonicalGroups()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto video = directory.filePath("film.webm");
        QVERIFY(put(video, "fake"));
        const Mapping mapping{video, {
            {"Zusatz B", "१", "1", {}}, {"Palatale", "च", "ca", {}},
            {"Vokal", "अ", "a", {}}, {"Zusatz A", "२", "2", {}},
            {"Vokale", "आ", "ā", {}}, {"palatal", "छ", "cha", {}},
            {"Velare", "क", "ka", {}}, {"Konjunkte", "ज्ञ", "jña", {}}
        }};
        const auto groups = mapping.groups();
        QStringList names;
        for (const auto &group : groups)
            names << group.name;
        QCOMPARE(names, QStringList({"Vokale", "Gutturale", "Palatale", "Konjunkte",
                                     "Zusatz B", "Zusatz A"}));
        QCOMPARE(groups[0].indices, QVector<int>({2, 4}));
        QCOMPARE(groups[2].indices, QVector<int>({1, 5}));
        const auto path = directory.filePath("gruppen.json");
        QCOMPARE(MappingFile::write(path, mapping), QString());
        Mapping loaded;
        QCOMPARE(MappingFile::read(path, loaded), QString());
        QVERIFY(mapping == loaded);
    }

    // Der Bestand gilt nur für die konkrete Filmfassung. Der Test liest
    // die mitgelieferte Zuordnung auch ohne den externen Film.
    void referenceLesson()
    {
        Mapping lesson;
        const auto path = QFINDTESTDATA("../examples/M07.json");
        QCOMPARE(MappingFile::read(path, lesson), QString());
        QCOMPARE(lesson.validateDuration(691289), QString());
        QCOMPARE(lesson.aksharas.size(), 49);
        const QStringList expected{
            "अ a आ ā इ i ई ī उ u ऊ ū ऋ ṛ", "ए e ऐ ai ओ o औ au", "अं aṃ", "अः aḥ",
            "क ka ख kha ग ga घ gha ङ ṅa", "च ca छ cha ज ja झ jha ञ ña",
            "ट ṭa ठ ṭha ड ḍa ढ ḍha ण ṇa", "त ta थ tha द da ध dha न na",
            "प pa फ pha ब ba भ bha म ma", "य ya र ra ल la व va",
            "श śa ष ṣa स sa", "ह ha", "क्ष kṣa त्र tra ज्ञ jña"
        };
        const auto groups = lesson.groups();
        QCOMPARE(groups.size(), expected.size());
        qint64 previousEnd = 0;
        int next = 0;
        for (int i = 0; i < groups.size(); ++i) {
            QCOMPARE(groups[i].name, standardGroups().at(i));
            QStringList row;
            for (int index : groups[i].indices) {
                QCOMPARE(index, next++);
                const auto &entry = lesson.aksharas.at(index);
                row << entry.devanagari << entry.iast;
                QVERIFY2(entry.segment.has_value(), qPrintable(entry.devanagari));
                QVERIFY2(entry.segment->start >= previousEnd, qPrintable(entry.devanagari));
                previousEnd = entry.segment->end;
            }
            QCOMPARE(row.join(' '), expected[i]);
        }
    }

    void normalizedDuplicates()
    {
        Mapping mapping{"/film.webm", examples()};
        mapping.aksharas[1].devanagari = "\u0958";
        mapping.aksharas[3].devanagari = "\u0915\u093c";
        const auto error = mapping.validateStructure();
        QVERIFY(error.contains("devanagari"));
        QVERIFY(error.contains("Eintrag 4"));
        QVERIFY(error.contains("Eintrag 2"));
    }

    void invalidJson_data();

    void invalidJson()
    {
        QFETCH(QByteArray, data);
        QFETCH(QString, expected);
        QTemporaryDir dir;
        const auto path = dir.filePath("invalid.json");
        QVERIFY(put(path, data));
        const Mapping original{"/still-here.webm", examples()};
        auto result = original;
        const auto error = MappingFile::read(path, result);
        QVERIFY2(error.contains(expected), qPrintable(error));
        QVERIFY(result == original);
    }

    void roundTrip()
    {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir("neuer Ort"));
        const auto video = dir.filePath("Übung.webm");
        const auto path = dir.filePath("erste.json");
        const auto other = dir.filePath("neuer Ort/zweite.json");
        QVERIFY(put(video, "Video"));
        MappingDocument doc;
        QCOMPARE(doc.beginNew(video), QString());
        QVERIFY(!doc.isActive());
        QVERIFY(!doc.activate(video, 0).isEmpty());
        QCOMPARE(doc.activate(video, 600), QString());
        QVERIFY(doc.isModified());
        QCOMPARE(doc.saveAs(path), QString());
        QVERIFY(!doc.isModified());
        Mapping empty;
        QCOMPARE(MappingFile::read(path, empty), QString());
        QVERIFY(empty.aksharas.isEmpty());
        QCOMPARE(empty.video, video);

        QCOMPARE(doc.replaceEntries(examples()), QString());
        QVERIFY(doc.isModified());
        QCOMPARE(doc.save(), QString());
        QCOMPARE(doc.saveAs(other), QString());
        const auto json = QJsonDocument::fromJson(contents(other)).object();
        QCOMPARE(json.value("video").toString(), QString("../Übung.webm"));
        const auto unmarked = json.value("aksharas").toArray().at(1).toObject();
        QVERIFY(!unmarked.contains("start") && !unmarked.contains("end"));

        MappingDocument reopened;
        QCOMPARE(reopened.beginOpen(other), QString());
        QCOMPARE(reopened.pendingVideo(), video);
        QVERIFY(!reopened.isActive());
        QCOMPARE(reopened.activate(video, 600), QString());
        QVERIFY(reopened.mapping() == doc.mapping());
        QVERIFY(!reopened.isModified());
        auto changed = examples();
        changed[3].segment->end = 601;
        QVERIFY(!reopened.replaceEntries(changed).isEmpty());
        QVERIFY(!reopened.isModified());
        changed[3].segment->end = 505;
        QCOMPARE(reopened.replaceEntries(changed), QString());
        QVERIFY(reopened.isModified());
        QCOMPARE(reopened.replaceEntries(examples()), QString());
        QVERIFY(!reopened.isModified());
        QCOMPARE(reopened.replaceEntries(changed), QString());
        QCOMPARE(reopened.save(), QString());
        Mapping reloaded;
        QCOMPARE(MappingFile::read(other, reloaded), QString());
        QVERIFY(reloaded.aksharas == changed);
        QCOMPARE(MappingFile::read(path, reloaded), QString());
        QVERIFY(reloaded.aksharas == examples());
    }

    void absoluteVideoAndLargeTimes()
    {
        QTemporaryDir dir;
        const auto video = dir.filePath("film.webm");
        const auto path = dir.filePath("liste.json");
        QVERIFY(put(video, "Video"));
        const QJsonObject entry{{"group", "Konsonanten"}, {"devanagari", "क"},
                                {"iast", "ka"}, {"start", 4000000000LL}, {"end", 4000000123LL}};
        const QJsonObject root{{"version", 1}, {"video", video}, {"aksharas", QJsonArray{entry}}};
        QVERIFY(put(path, QJsonDocument(root).toJson()));
        MappingDocument doc;
        QCOMPARE(doc.beginOpen(path), QString());
        QCOMPARE(doc.pendingVideo(), video);
        QCOMPARE(doc.activate(video, 4000000123LL), QString());
        QCOMPARE(doc.save(), QString());
        Mapping reloaded;
        QCOMPARE(MappingFile::read(path, reloaded), QString());
        const auto segment = reloaded.aksharas.first().segment;
        QVERIFY(segment);
        QCOMPARE(segment->start, 4000000000LL);
        QCOMPARE(segment->end, 4000000123LL);
    }

    void missingVideo()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("liste.json");
        const auto missing = dir.filePath("fehlend.webm");
        const auto replacement = dir.filePath("ersatz.webm");
        const auto previous = dir.filePath("bisher.webm");
        QVERIFY(put(missing, "wird entfernt") && put(replacement, "Ersatz") && put(previous, "alt"));
        QCOMPARE(MappingFile::write(path, {missing, examples()}), QString());
        QVERIFY(QFile::remove(missing));
        MappingDocument doc;
        QCOMPARE(doc.beginNew(previous), QString());
        QCOMPARE(doc.activate(previous, 800), QString());
        QCOMPARE(doc.replaceEntries(examples()), QString());
        const auto original = doc.mapping();
        const auto invalid = dir.filePath("defekt.json");
        QVERIFY(put(invalid, "{"));
        QVERIFY(!doc.beginOpen(invalid).isEmpty());
        QVERIFY(doc.mapping() == original && doc.isModified());
        QCOMPARE(doc.beginOpen(path), QString());
        QVERIFY(doc.needsReplacement());
        QCOMPARE(doc.pendingVideo(), missing);
        QVERIFY(!doc.activate(replacement, 800).isEmpty());
        doc.cancelOpen();
        QVERIFY(!doc.activate(replacement, 800).isEmpty());
        QVERIFY(doc.mapping() == original && doc.isModified());

        QCOMPARE(doc.beginOpen(path), QString());
        QVERIFY(!doc.confirmReplacement(missing).isEmpty());
        QCOMPARE(doc.confirmReplacement(replacement), QString());
        QVERIFY(!doc.needsReplacement());
        QVERIFY(!doc.activate(previous, 800).isEmpty());
        const auto error = doc.activate(replacement, 200);
        QVERIFY(error.contains("आ") && error.contains("क"));
        QVERIFY(doc.mapping() == original && doc.filePath().isEmpty());
        QCOMPARE(doc.duration(), 800);
        QCOMPARE(doc.activate(replacement, 600), QString());
        QCOMPARE(doc.mapping().video, replacement);
        QVERIFY(doc.mapping().aksharas == examples());
        QCOMPARE(doc.filePath(), path);
        QVERIFY(doc.isModified());
        QCOMPARE(doc.save(), QString());
        QVERIFY(!doc.isModified());
        QCOMPARE(doc.beginOpen(path), QString());
        QCOMPARE(doc.pendingVideo(), replacement);
    }

    void protectsVideoAndSavedState()
    {
        QTemporaryDir dir;
        const auto video = dir.filePath("video.webm");
        const auto sym = dir.filePath("sym.json");
        const auto hard = dir.filePath("hard.json");
        const auto path = dir.filePath("liste.json");
        QVERIFY(put(video, "unverändert"));
        QVERIFY(QFile::link(video, sym));
        QCOMPARE(::link(QFile::encodeName(video), QFile::encodeName(hard)), 0);
        MappingDocument doc;
        QCOMPARE(doc.beginNew(video), QString());
        QCOMPARE(doc.activate(video, 600), QString());
        QCOMPARE(doc.saveAs(path), QString());
        const auto saved = contents(path);
        QCOMPARE(doc.replaceEntries(examples()), QString());
        for (const auto &alias : {video, sym, hard, dir.filePath("./video.webm")}) {
            QVERIFY(doc.saveAs(alias).contains("Videodatei"));
            QCOMPARE(contents(alias), QByteArray("unverändert"));
        }
        QVERIFY(!doc.saveAs(dir.filePath("nicht-vorhanden/test.json")).isEmpty());
        // Das Ziel bleibt beschreibbar, aber im Verzeichnis kann Qt keine
        // temporäre Datei anlegen. Direktes Überschreiben wäre hier fatal.
        const auto permissions = QFileInfo(dir.path()).permissions();
        QVERIFY(QFile::setPermissions(dir.path(), QFile::ReadOwner | QFile::ExeOwner));
        const auto blocked = !QFileInfo(dir.path()).isWritable();
        const auto error = blocked ? doc.save() : QString();
        QVERIFY(QFile::setPermissions(dir.path(), permissions));
        if (blocked)
            QVERIFY(!error.isEmpty());
        QVERIFY(doc.isModified());
        QCOMPARE(doc.filePath(), path);
        QCOMPARE(contents(path), saved);
        QCOMPARE(doc.save(), QString());
        QVERIFY(!doc.isModified());
        QVERIFY(contents(path) != saved);
    }
};

void TestMapping::invalidJson_data()
{
    QTest::addColumn<QByteArray>("data");
    QTest::addColumn<QString>("expected");
    const auto root = [](QByteArray json, QString message) {
        QTest::newRow(json.constData()) << json << message;
    };
    root("{", "JSON");
    root("[]", "Objekt");
    root("{}", "version");
    root(R"({"version":2})", "version");
    root(R"({"version":"1"})", "version");
    root(R"({"version":1,"extra":null})", "extra");
    root(R"({"version":1,"aksharas":[]})", "video");
    root(R"({"version":1,"video":"test","aksharas":{}})", "aksharas");
    root(R"({"version":1,"video":"https://host/test","aksharas":[]})", "video");
    root(R"({"version":1,"video":"//host/test","aksharas":[]})", "video");
    root(R"({"version":1,"video":"file:///test","aksharas":[]})", "video");
    root(R"({"version":1,"video":"test","aksharas":[null]})", "Eintrag 1");

    const auto entry = [](QByteArray fields, QString message) {
        const QByteArray data = R"({"version":1,"video":"test.webm","aksharas":[{)"
            + fields + "}]}";
        QTest::newRow(fields.constData()) << data << message;
    };
    entry(R"("group":"V","iast":"a")", "devanagari");
    entry(R"("group":" ","devanagari":"अ","iast":"a")", "group");
    entry(R"("group":"V","devanagari":"अ","iast":"\u200b")", "iast");
    entry(R"("group":"V","devanagari":"अ","iast":42)", "iast");
    const QByteArray base = R"("group":"V","devanagari":"अ","iast":"a",)";
    entry(base + R"("other":1)", "other");
    entry(base + R"("start":0)", "end");
    entry(base + R"("end":42)", "start");
    entry(base + R"("start":-1,"end":1)", "start");
    entry(base + R"("start":1.5,"end":2)", "start");
    entry(base + R"("start":0,"end":1.1)", "end");
    entry(base + R"("start":null,"end":null)", "start");
    entry(base + R"("start":false,"end":10)", "start");
    entry(base + R"("start":42,"end":42)", "end");
    entry(base + R"("start":43,"end":42)", "end");
    entry(base + R"("start":0,"end":9007199254740993)", "end");
}

QTEST_GUILESS_MAIN(TestMapping)
#include "test_mapping.moc"
