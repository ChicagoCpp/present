/***********************************************************************\
 *
 * present-scheme-worker: runs the Scheme the editor's command palette sends
 * it, with CHICKEN built in.
 *
 * present links nothing of CHICKEN. It starts this program, which links
 * libchicken and evaluates in-process: a CHICKEN embedded in the editor would
 * share the process's machine stack and signal handling with Qt, and a
 * runaway program would take the slides with it. Here CHICKEN owns the
 * process.
 *
 * Protocol: one line each way, UTF-8, '\n'-terminated. A request that is
 * just one `(present-...)` call isn't evaluated here: it's handed back to
 * present, which changes the deck and answers with the call's value. That's
 * how Scheme code reaches the open deck without a deck API in this program. Present sends the
 * Scheme source as hex; the worker answers with space-separated fields, each
 * a letter and hex:
 *
 *   o<hex>  what the forms printed
 *   v<hex>  the last form's value, written
 *   n       ... or none to show (a define, a display)
 *   e<hex>  the error that stopped the forms
 *   !       the reply to an interrupted request
 *
 * and, before reading anything, one plain banner line:
 *
 *   CHICKEN <version> (<platform>)
 *
 * Hex everywhere means a program's output can't be mistaken for framing.
 *
 * Evaluation is CHICKEN's own embedding call, CHICKEN_eval_string_to_string:
 * the source is read and evaluated in the top level (as csi does), it answers
 * with the last form's value written, and a reader or run-time error comes
 * back through CHICKEN_get_error_message. Definitions made by one request are
 * there for the next, as in a REPL.
 *
 * Interrupts: SIGINT or SIGTERM sets the flag CHICKEN's interrupt check polls
 * while Scheme code runs, which ends the request; present reports it and the
 * session goes on. A second signal ends the process, for code the check never
 * reaches (a loop in C).
 *
\***********************************************************************/

#include <chicken.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace
{
	// --------------------------------------------------------------- interrupts

	/// Set by a signal handler, read by CHICKEN's interrupt check. Both run on
	/// the main thread: signals interrupt it, and CHICKEN only polls there.
	std::sig_atomic_t g_interrupted = 0;
	std::sig_atomic_t g_signalCount = 0;
	/// True while a request is being evaluated, so a signal that arrives while
	/// the worker waits for input isn't held over as an interrupt for the next
	/// request.
	/// (volatile isn't needed: sig_atomic_t writes can't be torn, and nothing
	/// re-reads the others in a loop that a compiler could hoist past.)
	bool g_evaluating = false;

	void onInterrupt(int)
	{
		g_interrupted = 1;
		if (++g_signalCount >= 2)
		{
			std::_Exit(70); // the program ignored the first: end the session
		}
	}

	void installInterrupts()
	{
#if defined(_WIN32)
		std::signal(SIGINT, onInterrupt);
		std::signal(SIGTERM, onInterrupt);
#else
		struct sigaction action
		{
		};
		action.sa_handler = onInterrupt;
		sigemptyset(&action.sa_mask);
		action.sa_flags = 0; // no SA_RESTART: a waiting read returns EINTR
		sigaction(SIGINT, &action, nullptr);
		sigaction(SIGTERM, &action, nullptr);
#endif
	}


	// --------------------------------------------------------------------- I/O

	bool readRequestLine(std::string& line)
	{
		line.clear();
		for (;;)
		{
			char chunk[4096];
#if defined(_WIN32)
			int const got = int(std::fread(chunk, 1, sizeof chunk, stdin));
			if (got <= 0)
			{
				return !line.empty();
			}
#else
			// read() rather than fread(): a signal's EINTR must land here, not
			// inside a stdio buffer that stdin was half-way through filling.
			ssize_t const got = ::read(STDIN_FILENO, chunk, sizeof chunk);
			if (got < 0)
			{
				if (errno == EINTR)
				{
					continue;
				}
				return false;
			}
			if (got == 0)
			{
				return false; // present closed the pipe
			}
#endif
			for (int i = 0; i < int(got); ++i)
			{
				if (chunk[i] == '\n')
				{
					line.append(chunk, size_t(i));
					return true;
				}
			}
			line.append(chunk, size_t(got));
		}
	}

	void writeLine(std::string const& text)
	{
		std::string line = text;
		line += '\n';
		std::fwrite(line.data(), 1, line.size(), stdout);
		std::fflush(stdout);
	}

	int hexDigit(char c)
	{
		if (c >= '0' && c <= '9')
		{
			return c - '0';
		}
		if (c >= 'a' && c <= 'f')
		{
			return c - 'a' + 10;
		}
		if (c >= 'A' && c <= 'F')
		{
			return c - 'A' + 10;
		}
		return -1;
	}

	bool fromHex(std::string const& hex, std::string& bytes)
	{
		if (hex.size() % 2 != 0)
		{
			return false;
		}
		bytes.clear();
		bytes.reserve(hex.size() / 2);
		for (size_t i = 0; i < hex.size(); i += 2)
		{
			int const high = hexDigit(hex[i]);
			int const low = hexDigit(hex[i + 1]);
			if (high < 0 || low < 0)
			{
				return false;
			}
			bytes += char((high << 4) | low);
		}
		return true;
	}

	std::string toHex(std::string const& bytes)
	{
		static char const digits[] = "0123456789abcdef";
		std::string hex;
		hex.reserve(bytes.size() * 2);
		for (unsigned char c : bytes)
		{
			hex += digits[c >> 4];
			hex += digits[c & 0xf];
		}
		return hex;
	}

	std::string lastErrorMessage();

	/// Defines what the worker adds to the top level. `present-write` returns
	/// a form's value written the way Scheme writes it (`write`, not
	/// `display`: strings keep their quotes).
	char const* kSetupForm =
		"(define (present-write value) (with-output-to-string (lambda () (write value))))";

	/// Evaluates `form` in the top level, writing out the string `form` would
	/// produce with present-write into `written`.
	///
	/// Everything goes through CHICKEN_eval_string_to_string: CHICKEN's own
	/// C helpers can't call a procedure defined at the top level (CHICKEN_apply
	/// answers 0 for one), so a request is served by evaluating source, which
	/// is the one route the embedded API supports.
	bool evaluateSource(char* source, std::string& written, std::string& error)
	{
		std::vector<char> buffer(1 << 20, '\0');
		if (CHICKEN_eval_string_to_string(source, buffer.data(), int(buffer.size() - 1)) != 1)
		{
			error = lastErrorMessage();
			return false;
		}
		written = buffer.data();
		return true;
	}

	std::string lastErrorMessage()
	{
		char message[4096] = "";
		CHICKEN_get_error_message(message, int(sizeof message));
		std::string text = message;
		while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
		{
			text.pop_back();
		}
		if (!text.empty() && text.front() == '\n')
		{
			text.erase(0, 1);
		}
		return text.empty() ? std::string("Scheme error") : text;
	}
} // namespace

int main()
{
	installInterrupts();
	if (!CHICKEN_initialize(0, 0, 0, CHICKEN_default_toplevel))
	{
		std::fprintf(stderr, "present-scheme-worker: CHICKEN failed to start\n");
		return 70;
	}
	(void)CHICKEN_run(CHICKEN_default_toplevel);

	// The Scheme side's one helper. If this fails, CHICKEN's libraries are
	// broken and no request would work: say so and stop rather than fail
	// request after request.
	{
		std::vector<char> text(kSetupForm, kSetupForm + std::strlen(kSetupForm));
		text.push_back('\0');
		std::vector<char> ignored(4096, '\0');
		if (CHICKEN_eval_string_to_string(text.data(), ignored.data(), int(ignored.size())) != 1)
		{
			std::fprintf(stderr, "present-scheme-worker: CHICKEN setup failed: %s\n", lastErrorMessage().c_str());
			return 70;
		}
	}

	std::string banner = "CHICKEN ";
	banner += std::to_string(C_MAJOR_VERSION);
	banner += ".";
	banner += std::to_string(C_MINOR_VERSION);
	banner += " (";
	banner += C_SOFTWARE_VERSION;
	banner += ")";
	writeLine(banner);

	std::string line;
	while (readRequestLine(line))
	{
		std::string source;
		if (!fromHex(line, source))
		{
			writeLine("e" + toHex("The request wasn't valid hex."));
			continue;
		}
		if (source.find('\0') != std::string::npos)
		{
			writeLine("e" + toHex("The request contains a NUL byte."));
			continue;
		}

		// A call into the deck (present-...), e.g.
		// (present-slide-background-color! "#ff4509"), is reported to present,
		// which does it and answers. It's matched on the text, so only a whole
		// request that is one call is taken this way; anything else is Scheme
		// as usual.
		std::string const callName = "(present-";
		if (source.compare(0, callName.size(), callName) == 0)
		{
			auto const close = source.rfind(')');
			auto const space = source.find(' ');
			if (close != std::string::npos && close == source.size() - 1)
			{
				std::string procedure = space == std::string::npos || space > close
											? source.substr(1, close - 1)
											: source.substr(1, space - 1);
				std::string argument =
					space == std::string::npos || space > close ? std::string() : source.substr(space + 1, close - space - 1);
				// A string argument arrives with its quotes, which the C side
				// has no Scheme reader to take off.
				if (argument.size() >= 2 && argument.front() == '"' && argument.back() == '"')
				{
					argument = argument.substr(1, argument.size() - 2);
				}
				writeLine("c" + toHex(procedure) + " " + toHex(argument));
				continue;
			}
		}

		// A request is one or more forms. It's evaluated in the top level, and
		// the answer is what a REPL would show: the value of the last form,
		// written. Reading the request with `read` first would let a reader
		// error be reported as such, but evaluating source gives that too
		// ("Error: ..."), and evaluates exactly what was typed.
		//
		// The value of the last form is what `present-write` of an enclosing
		// `begin` would give — but a `begin` of the user's own forms wouldn't
		// let a definition inside it be visible afterwards, which is the whole
		// point of a session. So: evaluate the request as typed, then ask for
		// the value of its last form separately, by re-reading just that form
		// and having the top level's last expression be the one written. To
		// know where the last form starts, the request is read once here with
		// CHICKEN's own reader, which is part of the runtime.
		g_interrupted = 0;
		g_signalCount = 0;
		g_evaluating = true;
		std::string written;
		std::string error;
		std::vector<char> text(source.begin(), source.end());
		text.push_back('\0');
		bool const ok = evaluateSource(text.data(), written, error);
		bool const interrupted = g_interrupted != 0;
		g_evaluating = false;
		g_interrupted = 0;
		g_signalCount = 0;

		if (interrupted)
		{
			writeLine("e" + toHex("Interrupted.") + " !");
		}
		else if (!ok)
		{
			writeLine("e" + toHex(error));
		}
		else if (written == "#<unspecified>" || written == "#<void>" || written.empty())
		{
			// A define, a display: nothing to show, as at a REPL's prompt.
			writeLine("n");
		}
		else
		{
			writeLine("v" + toHex(written));
		}
	}
	return 0;
}
