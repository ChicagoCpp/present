// Local copies of documents fetched from the web (no network used here).
#include "present/code/DownloadCache.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <gtest/gtest.h>

using present::code::DownloadCache;

TEST(DownloadCache, NamesCopiesAfterTheUrlsFile)
{
	QUrl const paper(QStringLiteral("https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2971r3.pdf"));
	QString const name = DownloadCache::fileNameFor(paper);
	EXPECT_TRUE(name.endsWith(QStringLiteral("-p2971r3.pdf"))) << name.toStdString();
	EXPECT_EQ(name, DownloadCache::fileNameFor(paper)) << "the same every run";
	EXPECT_NE(name, DownloadCache::fileNameFor(QUrl(QStringLiteral("https://example.com/p2971r3.pdf"))))
		<< "same file name, another URL";
	EXPECT_FALSE(DownloadCache::fileNameFor(QUrl(QStringLiteral("https://example.com/"))).isEmpty());
}

TEST(DownloadCache, LocalFilesPassThrough)
{
	DownloadCache cache(QStringLiteral("unused"));
	QUrl const local = QUrl::fromLocalFile(QStringLiteral("C:/talk/paper.pdf"));
	EXPECT_EQ(cache.localFile(local), local);
	QUrl const resource(QStringLiteral("qrc:/papers/paper.pdf"));
	EXPECT_EQ(cache.localFile(resource), resource);
}

TEST(DownloadCache, UsesACopyFromAnEarlierRun)
{
	QTemporaryDir folder;
	ASSERT_TRUE(folder.isValid());
	QUrl const paper(QStringLiteral("https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2971r3.pdf"));
	QFile copy(QDir(folder.path()).filePath(DownloadCache::fileNameFor(paper)));
	ASSERT_TRUE(copy.open(QIODevice::WriteOnly));
	copy.write("%PDF-1.7");
	copy.close();

	DownloadCache cache(folder.path());
	EXPECT_EQ(cache.localFile(paper), QUrl::fromLocalFile(copy.fileName()));
	EXPECT_TRUE(cache.error(paper).isEmpty());
}

TEST(DownloadCache, RefusesSchemesItCantFetch)
{
	DownloadCache cache(QStringLiteral("unused"));
	QUrl const ftp(QStringLiteral("ftp://example.com/paper.pdf"));
	EXPECT_TRUE(cache.localFile(ftp).isEmpty());
	EXPECT_FALSE(cache.error(ftp).isEmpty());
}
