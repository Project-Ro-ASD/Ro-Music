// SPDX-License-Identifier: GPL-3.0-or-later
#include "library/LibraryDatabase.h"
#include "library/LibraryRepository.h"
#include "library/LibraryScanner.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using RoMusic::LibraryDatabase;
using RoMusic::LibraryRepository;
using RoMusic::LibraryScanner;

namespace {

bool writeFixture(const QString &path, const QByteArray &contents)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

} // namespace

class LibraryScannerTest final : public QObject
{
    Q_OBJECT

private slots:
    void scansOffThreadAndReconcilesChanges();
};

void LibraryScannerTest::scansOffThreadAndReconcilesChanges()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    const QString nestedPath = rootPath + QStringLiteral("/nested");
    const QString skippedPath = rootPath + QStringLiteral("/skip" );
    QVERIFY(QDir().mkpath(nestedPath));
    QVERIFY(QDir().mkpath(skippedPath));
    QVERIFY(writeFixture(rootPath + QStringLiteral("/one.mp3"), "not-real-audio-one"));
    QVERIFY(writeFixture(nestedPath + QStringLiteral("/two.flac"), "not-real-audio-two"));
    QVERIFY(writeFixture(skippedPath + QStringLiteral("/hidden.mp3"), "excluded"));
    QVERIFY(writeFixture(rootPath + QStringLiteral("/notes.txt"), "ignored"));

    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));
    LibraryDatabase database(databasePath);
    QVERIFY(database.open());
    LibraryRepository repository(database);
    const qint64 rootId = repository.addLibraryRoot(rootPath);
    QVERIFY(rootId > 0);
    QVERIFY(repository.addExclusion(rootId, skippedPath));

    LibraryScanner scanner(databasePath);
    QHash<qint64, QStringList> exclusions;
    exclusions.insert(rootId, repository.exclusions(rootId));
    scanner.setConfiguration(repository.libraryRoots(), exclusions);
    QSignalSpy finishedSpy(&scanner, &LibraryScanner::scanFinished);

    scanner.start();
    QVERIFY(finishedSpy.wait(5000));
    QVERIFY2(scanner.lastError().isEmpty(), qPrintable(scanner.lastError()));
    QCOMPARE(scanner.discoveredFiles(), 2);
    QCOMPARE(scanner.metadataReadFiles(), 2);
    QCOMPARE(repository.tracks().size(), 2);

    finishedSpy.clear();
    scanner.start();
    QVERIFY(finishedSpy.wait(5000));
    QCOMPARE(scanner.metadataReadFiles(), 0);
    QCOMPARE(repository.tracks().size(), 2);

    QVERIFY(QFile::remove(nestedPath + QStringLiteral("/two.flac")));
    QVERIFY(writeFixture(rootPath + QStringLiteral("/one.mp3"), "changed-audio-size-and-content"));
    finishedSpy.clear();
    scanner.start();
    QVERIFY(finishedSpy.wait(5000));
    QCOMPARE(scanner.discoveredFiles(), 1);
    QCOMPARE(scanner.metadataReadFiles(), 1);
    QCOMPARE(repository.tracks().size(), 1);
}

QTEST_GUILESS_MAIN(LibraryScannerTest)

#include "LibraryScannerTest.moc"
