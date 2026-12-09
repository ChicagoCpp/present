#include "present/core/SchemeProcess.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>

#include <csignal>
#include <utility>

namespace present::core
{
	namespace
	{
		/// The worker's executable name (CMake names it the same per platform).
#if defined(Q_OS_WIN)
		constexpr auto kWorkerName = "present-scheme-worker.exe";
#else
		constexpr auto kWorkerName = "present-scheme-worker";
#endif

		/// The worker starts CHICKEN before it reads anything, so this only
		/// covers loading a small program.
		constexpr int kStartTimeoutMs = 10000;

		/// A "c <hex name> <hex argument>" line: a call the worker wants present
		/// to make (see src/scheme/worker.cpp).
		bool parseDeckCall(QByteArray const& line, QString& procedure, QString& argument)
		{
			QList<QByteArray> const fields = line.split(' ');
			if (fields.isEmpty() || fields.size() > 2 || fields[0].size() < 2 || fields[0][0] != 'c')
			{
				return false;
			}
			procedure = QString::fromUtf8(QByteArray::fromHex(fields[0].mid(1)));
			argument = fields.size() > 1 ? QString::fromUtf8(QByteArray::fromHex(fields[1])) : QString();
			return !procedure.isEmpty();
		}

		/// Decodes one reply line (see src/scheme/worker.cpp for the format):
		/// space-separated fields, each a letter and hex.
		///   "v" value, "n" no value, "e" error, "!" interrupted
		/// False when the line isn't a reply at all (a stray print of the
		/// program's own that bypassed the worker's capture).
		bool parseReply(QByteArray const& line, SchemeResult& result)
		{
			bool sawField = false;
			for (QByteArray const& field : line.split(' '))
			{
				if (field.isEmpty())
				{
					continue;
				}
				char const kind = field[0];
				QByteArray raw = QByteArray::fromHex(field.mid(1));
				// fromHex() silently drops bad pairs; reject a field that wasn't
				// all hex rather than show half a value.
				bool valid = raw.toHex() == field.mid(1).toLower();
				QString const text = QString::fromUtf8(raw);
				if (!valid)
				{
					return false;
				}
				switch (kind)
				{
				case 'v':
					result.value = text;
					result.hasValue = true;
					break;
				case 'n':
					break;
				case 'e':
					result.error = text;
					break;
				case '!':
					result.interrupted = true;
					break;
				default:
					return false;
				}
				sawField = true;
			}
			// An error means any value from a form before it is moot.
			if (!result.error.isEmpty() && !result.interrupted)
			{
				result = SchemeResult{.error = result.error};
			}
			return sawField;
		}
	} // namespace

	SchemeProcess::SchemeProcess(QObject* parent)
		: QObject(parent)
		, m_process(new QProcess(this))
	{
		m_process->setProcessChannelMode(QProcess::SeparateChannels);
		connect(m_process, &QProcess::readyReadStandardOutput, this, &SchemeProcess::onStdout);
		connect(
			m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
			&SchemeProcess::onFinished);
		// stderr carries only CHICKEN's own fatal messages; keep them for a
		// bug report instead of dropping them.
		connect(
			m_process, &QProcess::readyReadStandardError, this,
			[this]
			{
				QString const text = QString::fromUtf8(m_process->readAllStandardError()).trimmed();
				if (!text.isEmpty())
				{
					qWarning().noquote() << "present-scheme-worker:" << text;
				}
			});
	}

	SchemeProcess::~SchemeProcess()
	{
		stop();
	}

	QString SchemeProcess::workerPath()
	{
		// Beside present's executable on Linux and Windows (both sit in
		// <build>/bin). On macOS present is a bundle: the executable is in
		// present.app/Contents/MacOS while CMake puts the worker in <build>/bin,
		// three directories up. Look beside the executable first, then there,
		// so a bundle copied next to the worker works too.
		QDir const dir(QCoreApplication::applicationDirPath());
		QString const beside = dir.filePath(QString::fromLatin1(kWorkerName));
		if (QFileInfo::exists(beside))
		{
			return beside;
		}
		QString const inBin = dir.absoluteFilePath(
			QStringLiteral("../../..") + QLatin1Char('/') + QString::fromLatin1(kWorkerName));
		if (QFileInfo::exists(inBin))
		{
			return QDir::cleanPath(inBin);
		}
		return beside;
	}

	bool SchemeProcess::isRunning() const
	{
		return m_process->state() == QProcess::Running;
	}

	QString SchemeProcess::version() const
	{
		return m_version;
	}

	bool SchemeProcess::start(QString* error)
	{
		if (m_process->state() != QProcess::NotRunning)
		{
			return !m_version.isEmpty();
		}
		return startWorker(error);
	}

	bool SchemeProcess::startWorker(QString* error)
	{
		QString const path = workerPath();
		if (!QFileInfo(path).isExecutable())
		{
			if (error)
			{
				*error = tr("The Scheme worker isn't installed (%1 is missing). It's built when CHICKEN "
							"Scheme is found while configuring; install CHICKEN and build again.")
							 .arg(QDir::toNativeSeparators(path));
			}
			return false;
		}
		m_version.clear();
		m_replyBuffer.clear();
		m_process->start(path, {});
		if (!m_process->waitForStarted(kStartTimeoutMs))
		{
			if (error)
			{
				*error = tr("The Scheme worker couldn't start: %1").arg(m_process->errorString());
			}
			return false;
		}
		// It announces itself (one line) before reading any request. That line
		// must come off m_replyBuffer, not QProcess::readLine(): the
		// readyReadStandardOutput signal has already emptied QProcess's side
		// into onStdout(), and readLine() would see nothing while the banner
		// sat in the buffer as "unexpected output". Lines are only whole when
		// their newline has arrived, so wait for that.
		m_awaitingBanner = true;
		bool const up = m_process->waitForReadyRead(kStartTimeoutMs) && awaitBanner(kStartTimeoutMs);
		m_awaitingBanner = false;
		if (!up)
		{
			if (error)
			{
				*error = tr("The Scheme worker didn't answer: CHICKEN may not be installed correctly.");
			}
			m_stopping = true;
			m_process->kill();
			m_process->waitForFinished(2000);
			m_stopping = false;
			return false;
		}
		return true;
	}

	void SchemeProcess::setDeckCallHandler(DeckCall handler)
	{
		m_deckCall = std::move(handler);
	}

	void SchemeProcess::evaluate(QString const& source, std::function<void(SchemeResult)> done)
	{
		if (source.trimmed().isEmpty())
		{
			done(SchemeResult{});
			return;
		}
		m_queue.push_back({source, std::move(done)});
		pump();
	}

	void SchemeProcess::pump()
	{
		if (m_sent || m_queue.isEmpty())
		{
			return;
		}
		if (!isRunning())
		{
			QString error;
			if (!startWorker(&error))
			{
				Job const job = m_queue.takeFirst();
				job.done(SchemeResult{.error = error});
				return;
			}
		}
		m_sent = m_queue.takeFirst();
		// One line: the source as UTF-8 in hex, so its own newlines, spaces and
		// quotes need no escaping, then a newline.
		m_process->write(m_sent->source.toUtf8().toHex() + '\n');
	}

	bool SchemeProcess::awaitBanner(int timeoutMs)
	{
		QElapsedTimer clock;
		clock.start();
		while (!m_replyBuffer.contains('\n'))
		{
			int const left = timeoutMs - int(clock.elapsed());
			if (left <= 0 || m_process->state() != QProcess::Running)
			{
				return false;
			}
			// readyReadStandardOutput feeds m_replyBuffer through onStdout().
			if (!m_process->waitForReadyRead(left))
			{
				return false;
			}
		}
		qsizetype const newline = m_replyBuffer.indexOf('\n');
		m_version = QString::fromUtf8(m_replyBuffer.left(newline)).trimmed();
		m_replyBuffer.remove(0, newline + 1);
		return !m_version.isEmpty();
	}

	void SchemeProcess::onStdout()
	{
		m_replyBuffer += m_process->readAllStandardOutput();
		// During start(), lines belong to awaitBanner(): it takes the banner
		// off the front and anything after it is left for this. Nothing is
		// sent before the banner is read, so nothing early can be a reply.
		if (m_awaitingBanner)
		{
			return;
		}
		qsizetype newline = 0;
		while ((newline = m_replyBuffer.indexOf('\n')) >= 0)
		{
			QByteArray const line = m_replyBuffer.left(newline);
			m_replyBuffer.remove(0, newline + 1);
			if (line.isEmpty())
			{
				continue;
			}
			// A call present must make on Scheme's behalf: answer it, and the
			// request stays outstanding until the worker reports what its value
			// made the whole form do.
			QString procedure;
			QString argument;
			if (parseDeckCall(line, procedure, argument))
			{
				if (m_deckCall)
				{
					QString const value = m_deckCall(procedure, argument);
					m_process->write(value.toUtf8().toHex() + '\n');
				}
				else
				{
					m_process->write(QByteArrayLiteral("")); // nothing the deck can do
					m_process->write("\n");
				}
				continue;
			}
			SchemeResult result;
			if (!parseReply(line, result))
			{
				qWarning().noquote() << "present-scheme-worker: unexpected output:" << line;
				continue;
			}
			if (std::optional<Job> job = std::exchange(m_sent, std::nullopt))
			{
				job->done(result);
			}
			pump();
		}
	}

	void SchemeProcess::interrupt()
	{
		if (!m_sent || !isRunning())
		{
			return;
		}
		// The worker's signal handler sets the flag CHICKEN polls while Scheme
		// code runs. Windows has no such signal for a program started this
		// way; there the request is answered here and the worker is replaced,
		// which also loses the session's definitions (said so in the reply).
#if defined(Q_OS_WIN)
		m_stopping = true;
		m_process->kill();
		m_process->waitForFinished(5000);
		m_stopping = false;
		answerAll(SchemeResult{
			.error = QObject::tr("Interrupted (the Scheme session restarted)"), .interrupted = true});
#else
		if (::kill(pid_t(m_process->processId()), SIGINT) != 0)
		{
			answerAll(SchemeResult{.error = QObject::tr("Interrupted."), .interrupted = true});
		}
		// The worker answers "e<Interrupted.> !", which onStdout() delivers.
#endif
	}

	void SchemeProcess::stop()
	{
		if (m_process->state() == QProcess::NotRunning)
		{
			return;
		}
		m_stopping = true;
		m_process->closeWriteChannel();
		if (!m_process->waitForFinished(1500))
		{
			m_process->kill();
			m_process->waitForFinished(2000);
		}
		m_stopping = false;
		m_version.clear();
		answerAll(SchemeResult{.error = tr("The Scheme worker was stopped.")});
	}

	void SchemeProcess::answerAll(SchemeResult result)
	{
		std::optional<Job> sent = std::exchange(m_sent, std::nullopt);
		if (sent)
		{
			sent->done(result);
		}
		while (!m_queue.isEmpty())
		{
			Job const job = m_queue.takeFirst();
			job.done(result);
		}
	}

	void SchemeProcess::onFinished(int exitCode, QProcess::ExitStatus status)
	{
		onStdout(); // an answer written just before it ended
		m_version.clear();
		if (m_stopping)
		{
			answerAll(SchemeResult{.error = tr("The Scheme worker was stopped.")});
			return;
		}
		QString const why = status == QProcess::CrashExit
								? tr("it crashed")
								: tr("it exited with code %1").arg(exitCode);
		answerAll(SchemeResult{.error = tr("The Scheme worker stopped (%1).").arg(why)});
		emit failed(
			tr("The Scheme worker stopped (%1). Its definitions are gone; the next entry starts a new session.")
				.arg(why));
	}
} // namespace present::core
