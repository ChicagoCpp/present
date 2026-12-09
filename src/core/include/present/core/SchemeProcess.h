#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>

#include <functional>
#include <optional>

namespace present::core
{
	/// One answer from the Scheme worker: the last form's value, or the error
	/// that stopped the forms.
	struct SchemeResult
	{
		/// The last form's value, written the way Scheme writes it ("42",
		/// "\"hi\"", "(1 2 3)"). Only `hasValue` says whether there is one:
		/// a form that defines or displays something has none to show.
		QString value;
		bool hasValue = false;
		/// The reader or run-time error, as CHICKEN reports it, e.g.
		/// "Error: (car) bad argument type: 1".
		QString error;
		/// True when the error is an interrupt rather than the program's own.
		bool interrupted = false;

		bool operator==(SchemeResult const&) const = default;
	};

	/// The editor's end of the Scheme command palette: a client for the
	/// build's own `present-scheme-worker`, a small program with CHICKEN built
	/// in (src/scheme/). It evaluates one entry at a time, and definitions made
	/// by one entry are there for the next, as in a REPL.
	///
	/// Why a separate process: CHICKEN's garbage collector scans the machine
	/// stack and its scheduler expects to own the process's signals, which an
	/// editor full of Qt widgets, threads and native dialogs can't safely
	/// offer. In a worker it has a process of its own: an endless program can
	/// be interrupted without losing the editor, and a crash costs the
	/// session's definitions, not the slides.
	///
	/// A QProcess client rather than a socket: there's no port to find, and
	/// the operating system ends the worker when present exits.
	class SchemeProcess : public QObject
	{
		Q_OBJECT

	public:
		explicit SchemeProcess(QObject* parent = nullptr);
		~SchemeProcess() override;

		/// Where the worker sits: beside present's own executable.
		static QString workerPath();

		/// Starts the worker, unless it's running. Fails, with an explanation
		/// in `error`, when it isn't there or wouldn't start.
		bool start(QString* error);
		bool isRunning() const;

		/// The worker's banner once it's up, e.g.
		/// "CHICKEN 6.0.0 (macosx-unix-clang-arm64)"; empty before that.
		QString version() const;

		/// Evaluates `source` (one or more forms) and calls `done` once, from
		/// the event loop, with the answer. Entries are queued and run in
		/// order. An empty entry is answered at once with no value.
		void evaluate(QString const& source, std::function<void(SchemeResult)> done);

		/// Makes the deck reachable from Scheme: `present-…` procedures the
		/// worker sees are reported to `onCall` instead of being evaluated, and
		/// its answer is the call's value. (A worker can't touch the editor's
		/// objects itself, and that's the point of it being a separate process.)
		using DeckCall = std::function<QString(QString const& procedure, QString const& argument)>;
		void setDeckCallHandler(DeckCall handler);

		/// Stops the program that's running (an endless loop, say), as Ctrl+C
		/// does in a terminal: the entry is answered with "Interrupted." and
		/// the session keeps its definitions.
		void interrupt();

		/// Ends the worker.
		void stop();

	signals:
		/// The worker stopped by itself (it crashed). The next evaluate()
		/// starts a new one; its definitions are gone, as the message says.
		void failed(QString message);

	private:
		struct Job
		{
			QString source;
			std::function<void(SchemeResult)> done;
		};

		/// Sends the next job if the worker is free.
		void pump();
		bool startWorker(QString* error);
		/// Takes the worker's first line (its banner) out of the reply buffer.
		bool awaitBanner(int timeoutMs);
		void onStdout();
		void onFinished(int exitCode, QProcess::ExitStatus status);
		/// Answers the sent job (if any) and the queued ones with one result.
		void answerAll(SchemeResult result);

		QProcess* m_process;
		QString m_version;
		QList<Job> m_queue; ///< not sent yet
		std::optional<Job> m_sent; ///< sent, waiting for the reply
		QByteArray m_replyBuffer;
		DeckCall m_deckCall; ///< present's side of a `present-...` call, if set
		bool m_stopping = false; ///< stop() is underway: the exit isn't a failure
		/// True until the banner is read, so a reply can't be taken for one.
		bool m_awaitingBanner = false;
	};
} // namespace present::core
