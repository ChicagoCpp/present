#include "present/core/SyntaxHighlighter.h"

#include <QFileInfo>
#include <QHash>
#include <QSet>

namespace present::core
{
	namespace
	{
		/// What the tokenizer needs to know about a language.
		struct LanguageSpec
		{
			QStringList lineComments;	   ///< e.g. "//" or "#"
			QString blockCommentStart;	   ///< e.g. "/*"; empty if none
			QString blockCommentEnd;	   ///< e.g. "*/"
			QString quotes;				   ///< characters that open a string
			bool cppRawStrings = false;	   ///< R"delim( ... )delim"
			bool tripleQuotes = false;	   ///< Python """ ... """ and ''' ... '''
			bool stringPrefixes = false;   ///< Python r"", f"", b"", ...
			bool preprocessor = false;	   ///< a line starting with # is a directive
			bool dollarVariables = false;  ///< $NAME and ${NAME}
			bool caseInsensitive = false;  ///< keywords match in any case (CMake)
			bool callsAreFunctions = true; ///< name( is highlighted as a function
			QSet<QString> keywords;
			QSet<QString> types;
			QSet<QString> literals;
		};

		QSet<QString> words(char const* list)
		{
			QSet<QString> set;
			for (QString const& word : QString::fromLatin1(list).split(u' ', Qt::SkipEmptyParts))
			{
				set.insert(word);
			}
			return set;
		}

		LanguageSpec makeCpp()
		{
			LanguageSpec spec;
			spec.lineComments = {QStringLiteral("//")};
			spec.blockCommentStart = QStringLiteral("/*");
			spec.blockCommentEnd = QStringLiteral("*/");
			spec.quotes = QStringLiteral("\"'");
			spec.cppRawStrings = true;
			spec.preprocessor = true;
			spec.keywords = words(
				"alignas alignof and and_eq asm auto bitand bitor break case catch class "
				"co_await co_return co_yield compl concept const consteval constexpr constinit "
				"const_cast continue decltype default delete do dynamic_cast else enum explicit "
				"export extern final for friend goto if import inline module mutable namespace new "
				"noexcept not not_eq operator or or_eq override private protected public register "
				"reinterpret_cast requires return sizeof static static_assert static_cast struct "
				"switch template this thread_local throw try typedef typeid typename union using "
				"virtual volatile while xor xor_eq");
			spec.types = words(
				"bool char char8_t char16_t char32_t double float int long short signed unsigned "
				"void wchar_t size_t ssize_t ptrdiff_t intptr_t uintptr_t int8_t int16_t int32_t "
				"int64_t uint8_t uint16_t uint32_t uint64_t");
			spec.literals = words("true false nullptr NULL");
			return spec;
		}

		LanguageSpec makePython()
		{
			LanguageSpec spec;
			spec.lineComments = {QStringLiteral("#")};
			spec.quotes = QStringLiteral("\"'");
			spec.tripleQuotes = true;
			spec.stringPrefixes = true;
			spec.keywords = words(
				"and as assert async await break case class continue def del elif else except "
				"finally for from global if import in is lambda match nonlocal not or pass raise "
				"return try while with yield");
			spec.types = words("bool bytes dict float frozenset int list object set str tuple type");
			spec.literals = words("True False None self");
			return spec;
		}

		LanguageSpec makeCMake()
		{
			LanguageSpec spec;
			spec.lineComments = {QStringLiteral("#")};
			spec.quotes = QStringLiteral("\"");
			spec.dollarVariables = true;
			spec.caseInsensitive = true;
			spec.keywords = words(
				"if elseif else endif foreach endforeach while endwhile function endfunction "
				"macro endmacro return break continue block endblock");
			// Common argument keywords; CMake treats them case-sensitively, but
			// matching in any case does no harm here.
			spec.types = words(
				"public private interface static shared module object imported alias required "
				"components optional_components config version policy cache internal string "
				"bool path filepath force parent_scope target_file properties command "
				"depends working_directory comment verbatim append prepend");
			spec.literals = words("on off true false yes no y n");
			return spec;
		}

		LanguageSpec makeJson()
		{
			LanguageSpec spec;
			spec.quotes = QStringLiteral("\"");
			spec.callsAreFunctions = false;
			spec.literals = words("true false null");
			return spec;
		}

		LanguageSpec makeShell()
		{
			LanguageSpec spec;
			spec.lineComments = {QStringLiteral("#")};
			spec.quotes = QStringLiteral("\"'`");
			spec.dollarVariables = true;
			spec.callsAreFunctions = false;
			spec.keywords = words(
				"if then else elif fi for while until do done case esac function in select "
				"return break continue export local readonly declare unset shift source exit");
			spec.literals = words("true false");
			return spec;
		}

		LanguageSpec makeJavaScript(bool qml)
		{
			LanguageSpec spec;
			spec.lineComments = {QStringLiteral("//")};
			spec.blockCommentStart = QStringLiteral("/*");
			spec.blockCommentEnd = QStringLiteral("*/");
			spec.quotes = QStringLiteral("\"'`");
			spec.keywords = words(
				"async await break case catch class const continue debugger default delete do "
				"else export extends finally for function if import in instanceof let new of "
				"return static super switch this throw try typeof var void while with yield");
			spec.literals = words("true false null undefined NaN Infinity");
			if (qml)
			{
				spec.keywords += words("property signal readonly required alias component pragma on");
				spec.types = words(
					"bool int real double string url color date var list point rect size font "
					"vector2d vector3d matrix4x4");
			}
			return spec;
		}

		LanguageSpec const* specFor(QString const& language)
		{
			static QHash<QString, LanguageSpec> const specs{
				{QStringLiteral("cpp"), makeCpp()},
				{QStringLiteral("c"), makeCpp()},
				{QStringLiteral("python"), makePython()},
				{QStringLiteral("cmake"), makeCMake()},
				{QStringLiteral("json"), makeJson()},
				{QStringLiteral("shell"), makeShell()},
				{QStringLiteral("javascript"), makeJavaScript(false)},
				{QStringLiteral("qml"), makeJavaScript(true)},
			};
			auto const it = specs.constFind(language);
			return it == specs.constEnd() ? nullptr : &*it;
		}

		bool isIdentifierStart(QChar c)
		{
			return c.isLetter() || c == u'_';
		}

		bool isIdentifierChar(QChar c)
		{
			return c.isLetterOrNumber() || c == u'_';
		}

		/// Where the tokenizer is at the end of a line, for the next line.
		struct CarryOver
		{
			enum class Mode
			{
				Code,
				BlockComment,
				RawString,	  ///< `close` is the )delim" that ends it
				TripleString, ///< `close` is the """ or ''' that ends it
			};
			Mode mode = Mode::Code;
			QString close;
		};

		class LineTokenizer
		{
		public:
			LineTokenizer(LanguageSpec const& spec, QString const& line, CarryOver& carry)
				: m_spec(spec)
				, m_line(line)
				, m_carry(carry)
			{
			}

			std::vector<Token> run()
			{
				if (!finishCarriedOver())
				{
					return std::move(m_tokens);
				}
				bool atLineStart = true;
				while (m_pos < m_line.size())
				{
					QChar const c = m_line[m_pos];
					if (c.isSpace())
					{
						++m_pos;
						continue;
					}
					bool const firstOnLine = atLineStart;
					atLineStart = false;
					if (firstOnLine && m_spec.preprocessor && c == u'#')
					{
						directive();
						continue;
					}
					if (lineComment())
					{
						break;
					}
					if (blockComment() || rawString() || quotedString() || number() ||
						variable() || word())
					{
						continue;
					}
					++m_pos; // punctuation or an operator: plain
				}
				return std::move(m_tokens);
			}

		private:
			void add(qsizetype start, qsizetype end, TokenKind kind)
			{
				if (end > start)
				{
					m_tokens.push_back({int(start), int(end - start), kind});
				}
			}

			bool startsWith(QString const& text) const
			{
				return !text.isEmpty() && QStringView(m_line).mid(m_pos).startsWith(text);
			}

			/// Finishes a comment or string left open by an earlier line.
			/// Returns false if it takes up the whole of this line too.
			bool finishCarriedOver()
			{
				QString close;
				TokenKind kind = TokenKind::String;
				switch (m_carry.mode)
				{
				case CarryOver::Mode::Code:
					return true;
				case CarryOver::Mode::BlockComment:
					close = m_spec.blockCommentEnd;
					kind = TokenKind::Comment;
					break;
				case CarryOver::Mode::RawString:
				case CarryOver::Mode::TripleString:
					close = m_carry.close;
					break;
				}
				qsizetype const end = m_line.indexOf(close);
				if (end < 0)
				{
					add(0, m_line.size(), kind);
					m_pos = m_line.size();
					return false;
				}
				m_pos = end + close.size();
				add(0, m_pos, kind);
				m_carry = {};
				return true;
			}

			/// #include <header>, #define NAME, ...: the directive is highlighted,
			/// the rest of the line is tokenized as code.
			void directive()
			{
				qsizetype const start = m_pos++;
				while (m_pos < m_line.size() && m_line[m_pos].isSpace())
				{
					++m_pos;
				}
				qsizetype const nameStart = m_pos;
				while (m_pos < m_line.size() && isIdentifierChar(m_line[m_pos]))
				{
					++m_pos;
				}
				add(start, m_pos, TokenKind::Preprocessor);
				QStringView const name = QStringView(m_line).mid(nameStart, m_pos - nameStart);
				if (name == u"include" || name == u"import" || name == u"include_next")
				{
					while (m_pos < m_line.size() && m_line[m_pos].isSpace())
					{
						++m_pos;
					}
					if (m_pos < m_line.size() && m_line[m_pos] == u'<')
					{
						qsizetype const close = m_line.indexOf(u'>', m_pos);
						qsizetype const end = close < 0 ? m_line.size() : close + 1;
						add(m_pos, end, TokenKind::String);
						m_pos = end;
					}
				}
			}

			bool lineComment()
			{
				for (QString const& marker : m_spec.lineComments)
				{
					if (startsWith(marker))
					{
						add(m_pos, m_line.size(), TokenKind::Comment);
						m_pos = m_line.size();
						return true;
					}
				}
				return false;
			}

			bool blockComment()
			{
				if (!startsWith(m_spec.blockCommentStart))
				{
					return false;
				}
				qsizetype const start = m_pos;
				qsizetype const end =
					m_line.indexOf(m_spec.blockCommentEnd, m_pos + m_spec.blockCommentStart.size());
				if (end < 0)
				{
					m_carry.mode = CarryOver::Mode::BlockComment;
					m_pos = m_line.size();
				}
				else
				{
					m_pos = end + m_spec.blockCommentEnd.size();
				}
				add(start, m_pos, TokenKind::Comment);
				return true;
			}

			/// C++ raw strings: R"(...)", R"delim(...)delim", with u8R/uR/UR/LR prefixes.
			bool rawString()
			{
				if (!m_spec.cppRawStrings)
				{
					return false;
				}
				qsizetype p = m_pos;
				for (QStringView prefix : {u"u8", u"u", u"U", u"L"})
				{
					if (QStringView(m_line).mid(p).startsWith(prefix) &&
						QStringView(m_line).mid(p + prefix.size()).startsWith(u"R\""))
					{
						p += prefix.size();
						break;
					}
				}
				if (!QStringView(m_line).mid(p).startsWith(u"R\""))
				{
					return false;
				}
				qsizetype const open = m_line.indexOf(u'(', p + 2);
				if (open < 0)
				{
					return false;
				}
				QString const close =
					u')' + m_line.mid(p + 2, open - (p + 2)) + u'"';
				qsizetype const start = m_pos;
				qsizetype const end = m_line.indexOf(close, open + 1);
				if (end < 0)
				{
					m_carry = {CarryOver::Mode::RawString, close};
					m_pos = m_line.size();
				}
				else
				{
					m_pos = end + close.size();
				}
				add(start, m_pos, TokenKind::String);
				return true;
			}

			bool quotedString()
			{
				qsizetype start = m_pos;
				qsizetype p = m_pos;
				if (m_spec.stringPrefixes)
				{
					// r"..", f"..", b"..", rb"..", ... (Python)
					qsizetype q = p;
					while (q < m_line.size() && q - p < 2 &&
						   QStringLiteral("rRbBfFuU").contains(m_line[q]))
					{
						++q;
					}
					if (q > p && q < m_line.size() && m_spec.quotes.contains(m_line[q]))
					{
						p = q;
					}
				}
				if (p >= m_line.size() || !m_spec.quotes.contains(m_line[p]))
				{
					return false;
				}
				QChar const quote = m_line[p];
				if (m_spec.tripleQuotes && QStringView(m_line).mid(p).startsWith(QString(3, quote)))
				{
					QString const close(3, quote);
					qsizetype const end = m_line.indexOf(close, p + 3);
					if (end < 0)
					{
						m_carry = {CarryOver::Mode::TripleString, close};
						m_pos = m_line.size();
					}
					else
					{
						m_pos = end + 3;
					}
					add(start, m_pos, TokenKind::String);
					return true;
				}
				p += 1;
				while (p < m_line.size() && m_line[p] != quote)
				{
					p += m_line[p] == u'\\' ? 2 : 1;
				}
				m_pos = std::min<qsizetype>(p + 1, m_line.size());
				add(start, m_pos, TokenKind::String);
				return true;
			}

			bool number()
			{
				QChar const c = m_line[m_pos];
				bool const startsNumber =
					c.isDigit() || (c == u'.' && m_pos + 1 < m_line.size() && m_line[m_pos + 1].isDigit());
				if (!startsNumber)
				{
					return false;
				}
				qsizetype const start = m_pos;
				while (m_pos < m_line.size())
				{
					QChar const d = m_line[m_pos];
					bool const exponentSign =
						(d == u'+' || d == u'-') && m_pos > start &&
						QStringLiteral("eEpP").contains(m_line[m_pos - 1]) &&
						!QStringView(m_line).mid(start, 2).startsWith(u"0x", Qt::CaseInsensitive);
					// ' is C++'s digit separator: 1'000'000
					if (isIdentifierChar(d) || d == u'.' || d == u'\'' || exponentSign)
					{
						++m_pos;
					}
					else
					{
						break;
					}
				}
				add(start, m_pos, TokenKind::Number);
				return true;
			}

			bool variable()
			{
				if (!m_spec.dollarVariables || m_line[m_pos] != u'$')
				{
					return false;
				}
				qsizetype const start = m_pos;
				if (m_pos + 1 < m_line.size() && m_line[m_pos + 1] == u'{')
				{
					qsizetype const close = m_line.indexOf(u'}', m_pos + 2);
					m_pos = close < 0 ? m_line.size() : close + 1;
				}
				else
				{
					++m_pos;
					while (m_pos < m_line.size() && isIdentifierChar(m_line[m_pos]))
					{
						++m_pos;
					}
				}
				add(start, m_pos, TokenKind::Variable);
				return true;
			}

			bool word()
			{
				if (!isIdentifierStart(m_line[m_pos]))
				{
					return false;
				}
				qsizetype const start = m_pos;
				while (m_pos < m_line.size() && isIdentifierChar(m_line[m_pos]))
				{
					++m_pos;
				}
				QString word = m_line.mid(start, m_pos - start);
				if (m_spec.caseInsensitive)
				{
					word = word.toLower();
				}
				if (m_spec.keywords.contains(word))
				{
					add(start, m_pos, TokenKind::Keyword);
				}
				else if (m_spec.types.contains(word))
				{
					add(start, m_pos, TokenKind::Type);
				}
				else if (m_spec.literals.contains(word))
				{
					add(start, m_pos, TokenKind::Literal);
				}
				else if (m_spec.callsAreFunctions && followedByParenthesis())
				{
					add(start, m_pos, TokenKind::Function);
				}
				return true;
			}

			bool followedByParenthesis() const
			{
				qsizetype p = m_pos;
				while (p < m_line.size() && m_line[p] == u' ')
				{
					++p;
				}
				return p < m_line.size() && m_line[p] == u'(';
			}

			LanguageSpec const& m_spec;
			QString const& m_line;
			CarryOver& m_carry;
			qsizetype m_pos = 0;
			std::vector<Token> m_tokens;
		};
	} // namespace

	QString canonicalLanguage(QString const& language)
	{
		static QHash<QString, QString> const aliases{
			{QStringLiteral("c++"), QStringLiteral("cpp")},
			{QStringLiteral("cxx"), QStringLiteral("cpp")},
			{QStringLiteral("cc"), QStringLiteral("cpp")},
			{QStringLiteral("hpp"), QStringLiteral("cpp")},
			{QStringLiteral("py"), QStringLiteral("python")},
			{QStringLiteral("python3"), QStringLiteral("python")},
			{QStringLiteral("sh"), QStringLiteral("shell")},
			{QStringLiteral("bash"), QStringLiteral("shell")},
			{QStringLiteral("zsh"), QStringLiteral("shell")},
			{QStringLiteral("js"), QStringLiteral("javascript")},
			{QStringLiteral("ts"), QStringLiteral("javascript")},
			{QStringLiteral("typescript"), QStringLiteral("javascript")},
		};
		QString const lower = language.trimmed().toLower();
		QString const name = aliases.value(lower, lower);
		return specFor(name) ? name : QString();
	}

	QString languageForFileName(QString const& fileName)
	{
		QFileInfo const info(fileName);
		if (info.fileName().compare(u"CMakeLists.txt", Qt::CaseInsensitive) == 0)
		{
			return QStringLiteral("cmake");
		}
		static QHash<QString, QString> const byExtension{
			{QStringLiteral("cpp"), QStringLiteral("cpp")},
			{QStringLiteral("cc"), QStringLiteral("cpp")},
			{QStringLiteral("cxx"), QStringLiteral("cpp")},
			{QStringLiteral("c++"), QStringLiteral("cpp")},
			{QStringLiteral("cppm"), QStringLiteral("cpp")},
			{QStringLiteral("ixx"), QStringLiteral("cpp")},
			{QStringLiteral("h"), QStringLiteral("cpp")},
			{QStringLiteral("hh"), QStringLiteral("cpp")},
			{QStringLiteral("hpp"), QStringLiteral("cpp")},
			{QStringLiteral("hxx"), QStringLiteral("cpp")},
			{QStringLiteral("ipp"), QStringLiteral("cpp")},
			{QStringLiteral("inl"), QStringLiteral("cpp")},
			{QStringLiteral("tpp"), QStringLiteral("cpp")},
			{QStringLiteral("c"), QStringLiteral("c")},
			{QStringLiteral("cmake"), QStringLiteral("cmake")},
			{QStringLiteral("py"), QStringLiteral("python")},
			{QStringLiteral("pyw"), QStringLiteral("python")},
			{QStringLiteral("json"), QStringLiteral("json")},
			{QStringLiteral("sh"), QStringLiteral("shell")},
			{QStringLiteral("bash"), QStringLiteral("shell")},
			{QStringLiteral("zsh"), QStringLiteral("shell")},
			{QStringLiteral("js"), QStringLiteral("javascript")},
			{QStringLiteral("mjs"), QStringLiteral("javascript")},
			{QStringLiteral("ts"), QStringLiteral("javascript")},
			{QStringLiteral("qml"), QStringLiteral("qml")},
		};
		return byExtension.value(info.suffix().toLower());
	}

	std::vector<std::vector<Token>> highlight(QStringList const& lines, QString const& language)
	{
		std::vector<std::vector<Token>> result(size_t(lines.size()));
		LanguageSpec const* spec = specFor(canonicalLanguage(language));
		if (!spec)
		{
			return result;
		}
		CarryOver carry;
		for (qsizetype i = 0; i < lines.size(); ++i)
		{
			result[size_t(i)] = LineTokenizer(*spec, lines[i], carry).run();
		}
		return result;
	}
} // namespace present::core
