#include "MainWindow.h"
#include "MarkupHelper.h"
#include "present/core/Presentation.h"
#include "present/core/ScreenCapture.h"
#include "present/code/CodeListingModel.h"
#include "present/core/Slide.h"
#include "present/core/SlideTemplate.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqml.h>
#if PRESENT_HAS_WEBENGINE
#include <QtWebEngineQuick/qtwebenginequickglobal.h>
#endif

namespace
{
	/// The demo deck's look: "title" for the opening slide, "content" (the
	/// default) for most, and "code", a variant of "content" for code walkthroughs.
	void addTemplates(present::core::Presentation& deck)
	{
		using namespace present::core;
		QUrl const titlePicture = QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/assets/holiday_title.png"));
		// The deck's logo, top right on every slide (Logo below shows it).
		Logo const cornerLogo{.bounds = {.x = 0.865, .y = 0.05, .width = 0.11, .height = 0.11}};
		QString const ink = QStringLiteral("#0f172a");
		QString const accent = QStringLiteral("#2563eb");

		SlideTemplate content;
		content.displayName = QStringLiteral("Content");
		content.background = {.color = QStringLiteral("#ffffff"), .gradientTo = QStringLiteral("#eef2f7")};
		content.title.style.color = ink;
		content.title.bounds = {.x = 0.0625, .y = 0.06, .width = 0.8, .height = 0.18};
		content.body.style.color = QStringLiteral("#334155");
		content.decorations = {
			// An accent bar down the left edge, and a short rule under the title.
			Shape{.bounds = {.x = 0.0, .y = 0.0, .width = 0.008, .height = 1.0}, .fill = accent},
			Shape{
				.kind = Shape::Kind::Line,
				.bounds = {.x = 0.0625, .y = 0.27, .width = 0.12, .height = 0.0},
				.stroke = accent,
				.strokeWidth = 6.0},
			// A hairline above the footer.
			Shape{
				.kind = Shape::Kind::Line,
				.bounds = {.x = 0.025, .y = 0.915, .width = 0.95, .height = 0.0},
				.stroke = QStringLiteral("#cbd5e1"),
				.strokeWidth = 2.0},
			cornerLogo,
		};
		// The chapter's name; its progress is the bar along the bottom edge
		// (Footer::chapterBar), in the chapter's colour.
		// The note for attendees (Branding::notice) in the middle. It's long, so
		// the left part is the chapter alone, and the text a little smaller.
		content.footer.left = QStringLiteral("{chapter}");
		content.footer.center = QStringLiteral("{notice}");
		content.footer.style.size = 28.0;
		content.footer.style.color = QStringLiteral("#64748b");
		// Slides come in from the right, like turning a page; "code" and "busy"
		// are copies, so theirs do too.
		content.transition = {.kind = Transition::Kind::SlideFromRight, .durationMs = 450};
		deck.setTemplate(QStringLiteral("content"), content);

		// Code slides: the same look with a smaller title, leaving room for code.
		SlideTemplate code = content;
		code.displayName = QStringLiteral("Code");
		code.title.style.size = 80.0;
		code.title.bounds = {.x = 0.0625, .y = 0.05, .width = 0.8, .height = 0.13};
		std::get<Shape>(code.decorations[1]).bounds.y = 0.2;
		deck.setTemplate(QStringLiteral("code"), code);

		// Quotes: the same look, with the body centred both ways, larger and in
		// italics. The body box is symmetric, so centred in it is centred on the page.
		SlideTemplate quote = content;
		quote.displayName = QStringLiteral("Quote");
		quote.body.style.align = HAlign::Center;
		quote.body.style.verticalAlign = VAlign::Center;
		quote.body.style.size = 64.0;
		quote.body.style.italic = true;
		deck.setTemplate(QStringLiteral("quote"), quote);

		// The opening slide: dark, centred, no footer.
		SlideTemplate title;
		title.displayName = QStringLiteral("Title");
		title.background = {.color = ink, .gradientTo = QStringLiteral("#1e3a8a")};
		// A dark panel behind each piece of text, hugging it, so the text reads
		// over the picture while the picture still shows around and through it.
		Backdrop const panel{.color = ink, .opacity = 0.65, .padding = 24.0, .cornerRadius = 16.0, .fitToText = true};
		// Behind the sponsors' logos: light enough for dark logos, a little grey
		// so it doesn't glare against the dark picture.
		Panel const logoPanel{.color = QStringLiteral("#cbd5e1"), .opacity = 0.9, .padding = 20.0, .cornerRadius = 16.0};
		title.title = {
			.bounds = {.x = 0.1, .y = 0.1, .width = 0.8, .height = 0.22},
			.style = {.size = 130.0, .color = QStringLiteral("#ffffff"), .bold = true,
					  .align = HAlign::Center, .verticalAlign = VAlign::Bottom, .backdrop = panel}};
		title.subtitle = {
			.bounds = {.x = 0.1, .y = 0.37, .width = 0.8, .height = 0.14},
			.style = {.size = 52.0, .color = QStringLiteral("#8190d4"), .align = HAlign::Center, .backdrop = panel}};
		title.decorations = {
			Picture{.location = titlePicture, .bounds = {.x = 0, .y = 0, .width = 1, .height = 1}},
			// Who and when, just under the subtitle.
			Label{
				.text = QStringLiteral("{presenter}: {date}"),
				.bounds = {.x = 0.1, .y = 0.46, .width = 0.8, .height = 0.05},
				.style = {.size = 30.0, .color = QStringLiteral("#94a3b8"), .align = HAlign::Center,
						  .backdrop = {.color = ink, .opacity = 0.65, .padding = 12.0, .cornerRadius = 10.0,
									   .fitToText = true}}},
			// The deck's logo, large, below that; the sponsors in the bottom-left
			// corner, 0.05 in from the edges. Each sits on a light panel so dark
			// logos read over the dark picture. Only this template has a Sponsors
			// area, so sponsors show on the title slide alone.
			// The Chicago C++ logo's light blue needs a dark panel, unlike the
			// sponsor's dark lettering.
			Logo{
				.bounds = {.x = 0.39, .y = 0.55, .width = 0.22, .height = 0.2},
				.panel = {.color = ink, .opacity = 0.8, .padding = 20.0, .cornerRadius = 16.0}},
			Sponsors{
				.bounds = {.x = 0.05, .y = 0.71, .width = 0.3, .height = 0.24},
				.labelStyle = {.size = 34.0, .color = QStringLiteral("#e2e8f0"), .align = HAlign::Left,
							   .verticalAlign = VAlign::Bottom,
							   .backdrop = {.color = ink, .opacity = 0.65, .padding = 10.0, .cornerRadius = 10.0,
											.fitToText = true}},
				.labelHeight = 0.22,
				.spacing = 16.0,
				.panel = logoPanel},
		};
		// Only the note for attendees, bottom right (the sponsors are bottom
		// left), on a dark panel so it reads over the picture. This slide is up
		// while people arrive, so the note matters most here. No chapter: no bar.
		title.footer.left.clear();
		title.footer.right = QStringLiteral("{notice}");
		title.footer.style = {.size = 30.0, .color = QStringLiteral("#e2e8f0"), .verticalAlign = VAlign::Center,
							  .backdrop = {.color = ink, .opacity = 0.65, .padding = 10.0, .cornerRadius = 10.0,
										   .fitToText = true}};
		title.transition = {.kind = Transition::Kind::Fade, .durationMs = 800};
		deck.setTemplate(QStringLiteral("title"), title);

		// The closing slide: the quote look (body centred), with the branding
		// brought forward as on the title slide. The body takes the upper half;
		// below it the sponsors (left) and the deck's logo, large (right), in
		// place of the small corner logo.
		SlideTemplate conclusion = quote;
		conclusion.displayName = QStringLiteral("Conclusion");
		conclusion.body.bounds = {.x = 0.0625, .y = 0.28, .width = 0.875, .height = 0.3};
		conclusion.body.style.size = 56.0;
		conclusion.body.style.lineHeight = 1.2;
		std::erase_if(conclusion.decorations, [](Decoration const& d) { return std::holds_alternative<Logo>(d); });
		conclusion.decorations.push_back(Sponsors{
			.bounds = {.x = 0.12, .y = 0.6, .width = 0.36, .height = 0.29},
			.labelStyle = {.size = 34.0, .color = QStringLiteral("#64748b"), .align = HAlign::Center,
						   .verticalAlign = VAlign::Bottom},
			.labelHeight = 0.22,
			.spacing = 16.0,
			.panel = logoPanel});
		// The logo's light blue needs a dark panel, as on the title slide.
		conclusion.decorations.push_back(Logo{
			.bounds = {.x = 0.58, .y = 0.6, .width = 0.27, .height = 0.29},
			.panel = {.color = ink, .opacity = 0.9, .padding = 20.0, .cornerRadius = 16.0}});
		deck.setTemplate(QStringLiteral("conclusion"), conclusion);

		// A stage curtain and nothing else: no text, logo or footer. The title
		// fades into it; the slide after it opens it (Transition::Kind::Split).
		SlideTemplate curtain;
		curtain.displayName = QStringLiteral("Curtain");
		// Deep red under the picture, in case it's still loading as it fades in.
		curtain.background = {
			.color = QStringLiteral("#4a0508"),
			.image = QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/assets/curtains.jpg"))};
		curtain.title.visible = false;
		curtain.subtitle.visible = false;
		curtain.body.visible = false;
		curtain.footer.visible = false;
		curtain.transition = {.kind = Transition::Kind::Fade, .durationMs = 1500};
		deck.setTemplate(QStringLiteral("curtain"), curtain);

		// Text over a busy picture: backdrops tone the picture down behind the
		// text, and let some of it show through.
		SlideTemplate busy = content;
		busy.displayName = QStringLiteral("Over a picture");
		busy.background.image =
			QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/src/app/demo/busy-background.svg"));
		busy.decorations = {cornerLogo};
		busy.title.style.color = QStringLiteral("#ffffff");
		busy.title.style.backdrop = {
			.color = ink, .opacity = 0.7, .padding = 28.0, .cornerRadius = 16.0, .fitToText = true};
		busy.body.style.color = ink;
		busy.body.style.backdrop = {
			.color = QStringLiteral("#ffffff"),
			.opacity = 0.75,
			.padding = 32.0,
			.cornerRadius = 16.0,
			.borderColor = QStringLiteral("#ffffff"),
			.borderWidth = 4.0};
		// Right of the Features chapter's index column (its only slide is there).
		busy.body.bounds = {.x = 0.27, .y = 0.33, .width = 0.68, .height = 0.56};
		busy.footer.style.color = QStringLiteral("#ffffff");
		busy.footer.style.backdrop = {.color = ink, .opacity = 0.55, .padding = 10.0};
		deck.setTemplate(QStringLiteral("busy"), busy);

		deck.setDefaultTemplateKey(QStringLiteral("content"));

		// An item template: a viewer's comment, as a card. Items give its
		// fields: author, handle, time, likes, avatarColor and text.
		ItemTemplate comment;
		comment.displayName = QStringLiteral("Comment");
		comment.width = 700.0;
		comment.height = 200.0;
		comment.borderColor = QStringLiteral("#e2e8f0");
		comment.borderWidth = 2.0;
		comment.cornerRadius = 18.0;
		// Bounds are fractions of the 700x200 card: the avatar is 64 px round.
		comment.parts = {
			Shape{
				.kind = Shape::Kind::Ellipse,
				.bounds = {.x = 0.03, .y = 0.1, .width = 64.0 / 700.0, .height = 64.0 / 200.0},
				.fill = QStringLiteral("{avatarColor}")},
			Label{
				.text = QStringLiteral("{author:1}"),
				.bounds = {.x = 0.03, .y = 0.1, .width = 64.0 / 700.0, .height = 64.0 / 200.0},
				.style = {.size = 30.0, .color = QStringLiteral("#ffffff"), .bold = true, .align = HAlign::Center,
						  .verticalAlign = VAlign::Center}},
			Label{
				.text = QStringLiteral("{author}"),
				.bounds = {.x = 0.15, .y = 0.08, .width = 0.8, .height = 0.17},
				.style = {.size = 28.0, .color = ink, .bold = true, .verticalAlign = VAlign::Center}},
			Label{
				.text = QStringLiteral("{date}"),
				.bounds = {.x = 0.15, .y = 0.25, .width = 0.8, .height = 0.14},
				.style = {.size = 22.0, .color = QStringLiteral("#64748b"), .verticalAlign = VAlign::Center}},
			Label{
				.text = QStringLiteral("{text}"),
				.bounds = {.x = 0.15, .y = 0.43, .width = 0.81, .height = 0.37},
				.style = {.size = 30.0, .minimumScale = 0.6, .color = QStringLiteral("#1e293b"), .lineHeight = 1.05}},
		};
		comment.defaults = {
			{QStringLiteral("avatarColor"), QStringLiteral("#6366f1")},
			{QStringLiteral("date"), QStringLiteral("now")},
		};
		// Slammed down with a thunk. The sound is asked for a little before
		// the card lands, so it's heard as it lands (audio output lags ~50 ms).
		comment.transition = {
			.kind = Transition::Kind::Slam,
			.durationMs = 260,
			.sound = QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/src/app/demo/thunk.wav")),
			.soundDelayMs = 460,
		};
		deck.setItemTemplate(QStringLiteral("comment"), comment);

		// Whose deck it is, and who sponsors it: placed by the templates' Logo
		// and Sponsors decorations.
		deck.setBranding({
			.presenter = QStringLiteral("Robert Douglas"),
			.logo = QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/assets/ChicagoC++.png")),
			.sponsors = {{.name = QStringLiteral("Selby Jennings"),
						  .logo = QUrl::fromLocalFile(
							  QStringLiteral(PRESENT_SOURCE_DIR "/assets/selby_jennings_2022_large.png"))}},
			// In every footer that shows {notice}: all the templates here.
			.notice = QStringLiteral("Ask questions in Discord: https://discord.gg/D8pAC87Nnd"),
		});
	}

	void addRobsPresentation(present::core::Presentation& deck)
	{
		// Title
		deck.appendSlide(
			{
				.templateKey = QStringLiteral("title"),
				.title = QStringLiteral("Presenter's Present"),
				.subtitle = QStringLiteral("Presently Presenting Presentation Program, present, In C++"),
			 	.notes = QStringLiteral("")
			}
		);
		// The curtain: the title fades into it (the template's transition), and
		// it parts down the middle to show the first slide of the talk.
		deck.appendSlide({
			.templateKey = QStringLiteral("curtain"),
			.title = QStringLiteral("Curtain"),
			.notes = QStringLiteral("Next: the curtain opens."),
		});
		// Motivation
		// Created slide-ware several times over the years
		// Running these sessions, I toil over how to accomodate the myriad setups people have, when nothing integrates as I need it to.
		// People are often asking for projects they can help out in to build their resumes, learn some new tricks, etc.
		// Was at CppCon, noticing how naive slides can be
		// It's embarassing that software developers struggle with software meant to share ideas
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Why present")},
				// The curtain before it parts at the middle, the halves sliding off
				// to the sides, with a swoosh that swells and fades with their speed
				// (scripts/make_swoosh.ps1 makes it to match the 2.2 s).
				.entranceTransition = present::core::Transition{
					.kind = present::core::Transition::Kind::Split,
					.durationMs = 2200,
					.splitAt = 0.5,
					.sound = QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/src/app/demo/swoosh.wav")),
				},
				.title = QStringLiteral("Slideshows Suck"),
				.subtitle = QStringLiteral(""),
			 	.notes = QStringLiteral(
					u"[1] Lot's of manual operations meandering through UIs\n"
					u"[2] In order to make slides animate, you often need to duplicate an initial slide, modify the second slide, and use a transition between the two. Don't duplicate, reuse!\n"
					u"[3] After you've duplicated all those slides, you're bound to notice a bug in your code. Now you get to go back through and update the code across all your slides.\n"
					u"[4] Stories about A/V issues as an organizer:\n"
					u"Will the presenter's laptop have USB-C?\n"
					u"Thunderbolt? HDMI? How many? \n"
					u"Do they have an audio jack for the lapel mic?\n"
					u"Are they intending to show a video they expect the room and the zoom to hear? (cough, Bill, cough)\n"
					u"How's that going to work?! Does the room support audio?\n"
					u"How will their slides get on zoom? How will their audio get on Zoom?\n"
					u"What will happen if I let online attendees play audio? Who is going to moderate bad actors?\n"
					u"How many adaptors will I need?\n"
					u"[5] Lot's of manual operations meandering through UIs\n"),
				// Each bullet brings its own picture into the image display on the
				// right (the list is narrowed to the left to make room).
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"[fade] Cumbersome to create | image: cumbersome.svg\n"
							u"[left] Frequent slide duplication | image: duplication.svg\n"
							u"[right] Cascading changes upstream | image: cascade.svg\n"
							u"[bottom] Lack media support | image: media.svg\n"
							// A rainbow, a colour per character, from red (W) to blue (!);
							// typing counts only the characters, not the tags.
							u"[type] <font color=\"#e60000\">W</font><font color=\"#e64700\">e</font> "
							u"<font color=\"#e68d00\">c</font><font color=\"#e6d400\">a</font>"
							u"<font color=\"#b1e600\">n</font> "
							u"<font color=\"#6ae600\">d</font><font color=\"#23e600\">o</font> "
							u"<font color=\"#00e623\">b</font><font color=\"#00e66a\">e</font>"
							u"<font color=\"#00e6b1\">t</font><font color=\"#00d4e6\">t</font>"
							u"<font color=\"#008de6\">e</font><font color=\"#0047e6\">r</font>"
							u"<font color=\"#0000e6\">!</font> | image: better.svg"),
						.bounds = present::core::ImageDisplay::kBulletsBeside,
					},
				},
				.imageDisplays = {
					present::core::ImageDisplay{
						.folder = QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/src/app/demo/slideshows-suck/")),
						.panel = {.color = QStringLiteral("#ffffff"), .opacity = 1.0, .padding = 24.0, .cornerRadius = 18.0,
								  .borderColor = QStringLiteral("#e2e8f0"), .borderWidth = 3.0},
					},
				},
			}
		);
		// Viewers' comments, slammed onto the slide one per step with a thunk,
		// scattered and turned. The look is the deck's "comment" item template.
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Why present")},
				.title = QStringLiteral("Gaining Experience"),
				.notes = QStringLiteral(
					"People are often looking for how to build their skillset in an observable way\n"
					"Impact list: one comment per step, each with the template's slam and thunk.\n"
					"Places are scattered from the list's seed; the last one is larger, and pops in."),
				.impacts = {
					present::core::ImpactList{
						.items = present::core::impacts(
							u"author: devan | date: 9/20/26 | avatarColor: #f97316 |"
							u" Does anyone here work on any open source projects using C++ that are friendly to new contributors?\n"
							u"author: pablobear | date: 2/5/26 | avatarColor: #10b981 |"
							u" any other good c++ open source stuff to dive into?\n"
							u"author: Professional glue eater | date: 11/28/26 | avatarColor: #3b82f6 |"
							u" Regarding open source contributions, does anyone know a good guide for getting involved in a project?\n"
							u"author: DP | date: 10/12/26 | avatarColor: #8b5cf6 |"
							u"hi whats up im tryna put some open source in my resume but im completely new to it, is there any advice on how to look for good repos, if quant better. im not sure if the point of open source is to just look for random repos and edit them pretty lost here lol\n"
							u"author: C__27315 | date: 10/8/26 | avatarColor: #f43f5e |"
							u" do you know what are the interview expectations and difficulty difference between intern/ New Grad vs Experienced Hires (for non-quant background)? Also do you have any recommendations of what kind of open source projects to contribute and improve my code reading /writing/debugging skills?\n"
							u"[pop x1.2] author: Chris | date: 9/7/26  | avatarColor: #06b6d4 |"
							u"Anyone have suggestions on open source Cpp projects to beginner contributors?"),
						.templateKey = QStringLiteral("comment"),
						// Wide and low, under the title; a little smaller, so
						// six cards pile up without hiding one another.
						.area = {.x = 0.19, .y = 0.33, .width = 0.62, .height = 0.52},
						.scale = 0.85,
					},
				},
			}
		);
		// The Features chapter's index slide: its content is the chapter index,
		// a list of the chapter's other slides, large here. On the slides after
		// it glides into a column down the left and stays there, the current
		// slide's entry highlighted in the chapter's colour; their content sits
		// right of it (x from 0.24 or so).
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{
					.title = QStringLiteral("Features"),
					.index = present::core::ChapterIndex{
						.panel = {.color = QStringLiteral("#f1f5f9"), .opacity = 0.94, .padding = 14.0,
								  .cornerRadius = 18.0, .borderColor = QStringLiteral("#e2e8f0"), .borderWidth = 2.0},
					},
				},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromBottom},
				.title = QStringLiteral("Feature Ideas"),
				.notes = QStringLiteral("Let's take a look at some of the features we might utilize"),
			}
		);

		// Each bullet at its own step, with its own transition; see BulletList.h
		// for the short form.
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Features")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromBottom},
				.title = QStringLiteral("Bulleted Lists"),
				.notes = QStringLiteral(
					"[1] One bullet per step.\n"
					"[2] Each with its own transition.\n"
					"[6] Typed in.\n"
					"[7] Markup overrides the template's style for a few words."),
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"[fade] Bullets appear one step at a time\n"
							u"[left] Each with its own transition: sliding in from the left,\n"
							u"  [right] from the right,\n"
							u"  [top] from the top,\n"
							u"  [bottom] or from the bottom\n"
							u"[type] Or typed in, a character at a time, as if live\n"
							u"[fade] With <b>markup</b> for <font color=\"#2563eb\">colour</font> "
							u"and <i>style</i> where you want it"),
						.bounds = present::core::PageRect{.x = 0.25, .y = 0.33, .width = 0.7, .height = 0.56},
					},
				},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Features")},
				.entranceTransition = {},
				.title = QStringLiteral("Video"),
				.notes = QStringLiteral("Demonstrating an embedded video; click it, or press K/P in the show, to play"),
				.video = present::core::Video{
					.location = QUrl::fromLocalFile(
						QStringLiteral(PRESENT_ASSETS_DIR "/AI-Accelerated Model-Driven Development.mp4")),
					// Under the title, above the footer, right of the chapter index; 16:9.
					.bounds = {.x = 0.27, .y = 0.3, .width = 0.66, .height = 0.6},
				}
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Features")},
				.entranceTransition = {},
				.title = QStringLiteral("Screen Capture"),
				.subtitle = QStringLiteral(""),
			 	.body = QStringLiteral(""),
			 	.notes = QStringLiteral("Avoid needing to leave the slides to show off another program, just pop the window into your slides."),
				.screenCapture = present::core::ScreenCapture{ .bounds={.25,.3,.72,.6}}
			}
		);
		// Two listings whose steps interleave: "next" highlights Steps.h (1), then
		// usage.cpp (2), then Steps.h again (3) before moving to the next slide.
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Features")},
				.entranceTransition = {},
				.templateKey = QStringLiteral("code"),
				.title = QStringLiteral("Code Walkthrough"),
				.notes = QStringLiteral(
					"Next/previous step through the highlights before changing slides. "
					"Click a grey bar to show the lines it hides.\n"
					"[1] stateAt(): each element picks its latest state at or before the step.\n"
					"[2] Meanwhile the other listing moves on, and Steps.h keeps its highlight.\n"
					"[3] The search itself; usage.cpp clears its highlight."),
				.code = {
					present::core::SourceCode{
						.location = QUrl::fromLocalFile(
							QStringLiteral(PRESENT_SOURCE_DIR "/src/core/include/present/core/Steps.h")),
						.bounds = {.x = 0.24, .y = 0.24, .width = 0.44, .height = 0.66},
						.highlights = present::core::highlights(u"1: 23-24 | 3: 27-34"),
						.hidden = present::core::lines(u"1-17"),
					},
					present::core::SourceCode{
						.text = QStringLiteral(
							"struct Highlight { int step; Lines lines; };\n"
							"\n"
							"// Short for: highlights(u\"1: 23-24 | 3: 27-34\")\n"
							"std::vector<Highlight> highlights{\n"
							"    {.step = 1, .lines = lines(\"23-24\")},\n"
							"    {.step = 3, .lines = lines(\"27-34\")},\n"
							"};\n"
							"\n"
							"// At step 2 this listing moves on;\n"
							"// the other keeps its step-1 highlight.\n"
							"auto const* shown = stateAt(highlights, 2);\n"),
						.fileName = QStringLiteral("usage.cpp"),
						.bounds = {.x = 0.69, .y = 0.24, .width = 0.29, .height = 0.5},
						.highlights = present::core::highlights(u"2: 9-11 | 3: none"),
						.showLineNumbers = false,
					},
				},
			}
		);
		// A live web page: Compiler Explorer, recognised from the link (its
		// caption, and a larger zoom so its text reads in a room). Click into
		// it to edit and recompile; Esc still ends the show, and a click
		// outside the page gives the keys back to the show.
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Features")},
				.templateKey = QStringLiteral("code"),
				.title = QStringLiteral("Compiler Explorer"),
				.notes = QStringLiteral(
					"A live web page on the slide: godbolt.org/z/v943eTea4. Click into it to change the code "
					"and watch the assembly change; Esc still ends the show."),
				.webPages = {
					present::core::WebPage{
						.url = QUrl(QStringLiteral("https://godbolt.org/z/v943eTea4")),
						// Right of the chapter index, under the code template's title.
						.bounds = {.x = 0.24, .y = 0.24, .width = 0.74, .height = 0.66},
					},
				},
			}
		);
		// A PDF: a committee paper, downloaded once and kept. Each step moves
		// to another page, or pans and zooms within one (see PdfView.h).
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Features")},
				.templateKey = QStringLiteral("code"),
				.title = QStringLiteral("Papers and PDFs"),
				.notes = QStringLiteral(
					"A PDF on the slide: WG21 paper P2971R3, fetched from open-std.org once and kept for offline "
					"use.\n"
					"[1] Zoom into the abstract: steps pan and zoom within a page.\n"
					"[2] On to page 2: the implication operator's truth table.\n"
					"[3] Page 11: real code the new => token would break."),
				.pdfViews = {
					present::core::PdfView{
						.source = QUrl(QStringLiteral(
							"https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2971r3.pdf")),
						.bounds = {.x = 0.24, .y = 0.24, .width = 0.74, .height = 0.66},
						.pages = present::core::pdfPages(u"1 | 1 .1,.4,.8,.13 | 2 top | 11 top"),
					},
				},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Features")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::Fade, .durationMs = 700},
				.templateKey = QStringLiteral("busy"),
				.title = QStringLiteral("Text Over Pictures"),
				.body = QStringLiteral(
					"A backdrop behind text tones down a busy background so the text reads, "
					"while some of the picture still shows through.\n\n"
					"The title's backdrop hugs its text; the body's fills its box; the footer's "
					"runs along the bottom."),
				.notes = QStringLiteral("Template \"busy\": TextStyle::backdrop on the title, body and footer."),
			}
		);

		// Choices
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Choices")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromBottom},
				.title = QStringLiteral("Tool Choices"),
				.notes = QStringLiteral(
					u"[1] That's not to say we dont have use for other languages, but this is a project centered on building C++ experience, so C++ should be the main language.\n"
					u"[5] Technologies for handling audio and video output for a better VC experience. Minimally implemented at the moment.\n"
					u""),
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"C++, of course\n"
							u"Qt, cpp-httplib, Google Test\n"
							u"cmake + ninja\n"
							u"Windows, Linux, Mac\n"
							u"VB-Cable, PipeWire, BlackHole, Windows Media Foundation\n"
							u"VSCode\n"),
					},
				},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Choices")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromLeft},
				.title = QStringLiteral("Design Philosophies"),
				.notes = QStringLiteral(
					u"[1] We're here to learn. Building on projects that we can potentially help out on, is consistent with our own goals.\n"
					u"[2] Obviously, there's a lot of other options for creating slides. A lot of this could probably be replaced with off-the-shelf components. But where's the fun, adventure, and reward of that? If you have an idea on a better way to build a thing, try it out! Worst case scenario, it doesn't work well and it becomes a story on a branch.\n"
					u"[3] Failure is certainly an option. You can learn as much or more from failing as from success. The risk of failure coincides with the guarantee of experience, so you still win.\n"
					u"[4] My first boss told me once, \"don\'t be clever\". I was appalled. I get what he meant to convey, but that's not the goal here. This is a place to experiment and show off what can be done.\n"
					u"[5] I'm not kicking this off for people to kick each other. Bring your best attitude with you so that everyone can feel welcome to contribute"
					u"[6] To be honest, if this is successful, there's a good chance someone will come by at some point and replace your hard work with their hardwork. That doesn't erase the experience you gained, however, so try to be happy for their experience, as well"
					u"[7] I'm not going to be subtle about this: We want to hear what you learn! If you create something cool, please raise your hand to do a talk on it. Never given a talk before? We have many people here who have, and I'm sure we can find you a mentor, if needed."),
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"[fade] Everything open-source where possible\n"
							u"[fade] It's ok to re-invent the wheel\n"
							u"[right] Be brave\n"
							u"[right] Be clever\n"
							u"[right] Be aggresively welcoming\n"
							u"[right] Be humble\n"
							u"[bottom] Share what you learned!"),
					},
				},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Choices")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromBottom},
				.title = QStringLiteral("Why C++?"),
				.notes = QStringLiteral(""),
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"[pop] Because you can!\n"
							u"[left] Fun things, built fast\n"
							u"[left] Verbose at times? Sure. Cheaper every day, thanks to AI\n"
							u"[left] Setting up a build environment? Painful\n"
							u"  [type] “Dear Claude, please set up my environment to build C++ with Qt”\n"
							u"[bottom] About <b>10–20 hours</b>, all in"),
					},
				},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Choices")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromBottom},
				.templateKey = QStringLiteral("quote"),
				.title = QStringLiteral("Interviews and Job Advancement"),
				.body = QStringLiteral(
					"\"Interested people are interesting\"\n"
					"- Destin Sandlin (Smarter Every Day)\n"),
				.notes = QStringLiteral(
					"Story time about pandemic lunches with kids. Challenge to others to go "
					"be interested in a thing. Share the recommendations I make to younger "
					"devs: try to become a top 10% in a few things you like, and look for "
					"the intersection of those."),
			}
		);


		// Next Steps: three slides of what's still to do, each bullet bringing
		// its own picture (src/app/demo/next-steps/) into the display on the
		// right, as on "Slideshows Suck". The chapter is set on the first only.
		auto const nextStepsPictures = [] {
			return present::core::ImageDisplay{
				.folder = QUrl::fromLocalFile(QStringLiteral(PRESENT_SOURCE_DIR "/src/app/demo/next-steps/")),
				.panel = {.color = QStringLiteral("#ffffff"), .opacity = 1.0, .padding = 24.0, .cornerRadius = 18.0,
						  .borderColor = QStringLiteral("#e2e8f0"), .borderWidth = 3.0},
			};
		};
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Next Steps")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromBottom},
				.title = QStringLiteral("Content"),
				.notes = QStringLiteral(
					u"[1] A bunch of this is pretty slow.\n"
					u"[2] Better media integration.\n"
					u"[3] Remote display is started, but needs a solution for web hosting to reach the slide show."),
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"[left] Performance tuning | image: performance.svg\n"
							u"[left] Better media integration | image: media.svg\n"
							u"[left] Remote display | image: remote.svg"),
						.bounds = present::core::ImageDisplay::kBulletsBeside,
					},
				},
				.imageDisplays = {nextStepsPictures()},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Next Steps")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromRight},
				.title = QStringLiteral("Look and Feel"),
				.notes = QStringLiteral(
					u"[1] Varied project formats.\n"
					u"[2] Customization and plugins: transitions, layouts, media packs, etc.\n"
					u"[4] Theming.\n"
					u"[5] A GUI for creating slides."),
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"[fade] Varied project formats | image: formats.svg\n"
							u"[pop] Customization and plugins | image: plugins.svg\n"
							u"  [type] Transitions, layouts, media packs, …\n"
							u"[fade] Theming | image: themes.svg\n"
							u"[bottom] Slide creation GUI | image: gui.svg"),
						.bounds = present::core::ImageDisplay::kBulletsBeside,
					},
				},
				.imageDisplays = {nextStepsPictures()},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Next Steps")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromRight},
				.title = QStringLiteral("Streamlining the Project"),
				.notes = QStringLiteral(
					u"[1] Project management.\n"
					u"[2] GitHub workflows and actions.\n"
					u"[3] Build system expansion.\n"
					u"[4] Shipping pre-built binaries."),
				.bullets = {
					present::core::BulletList{
						.items = present::core::bullets(
							u"[right] Project management | image: project.svg\n"
							u"[right] GitHub workflows and actions | image: workflows.svg\n"
							u"[right] Build system expansion | image: build.svg\n"
							u"[slam] Shipping pre-built binaries | image: binaries.svg"),
						.bounds = present::core::ImageDisplay::kBulletsBeside,
					},
				},
				.imageDisplays = {nextStepsPictures()},
			}
		);
		deck.appendSlide(
			{
				.chapter = present::core::Chapter{.title = QStringLiteral("Conclusion")},
				.entranceTransition = present::core::Transition{.kind = present::core::Transition::Kind::SlideFromBottom},
				.templateKey = QStringLiteral("conclusion"),
				.title = QStringLiteral("Conclusion"),
				.body = QStringLiteral(
					"Thanks for listening! Please consider giving this project a shot.\n"
					"Hoping all your holidays are safe and enjoyable!\n"
					"https://github.com/ChicagoCpp/present"),
				.notes = QStringLiteral(""),
			}
		);
	}
} // namespace

int main(int argc, char* argv[])
{
#if PRESENT_HAS_WEBENGINE
	// Before the application object: WebEngine shares the GPU context with Qt
	// Quick, for web pages on slides (WebSurface.qml).
	QtWebEngineQuick::initialize();
#endif
	QApplication app(argc, argv);
	QApplication::setApplicationName(QStringLiteral("present"));
	QApplication::setOrganizationName(QStringLiteral("ChicagoCpp")); // QSettings location
	QApplication::setApplicationVersion(QStringLiteral(PRESENT_VERSION));
	// Used by CodeView.qml (import Present.Code).
	qmlRegisterType<present::code::CodeListingModel>("Present.Code", 1, 0, "CodeListingModel");
	// Used by BulletListView.qml (import Present.Text) to type text in.
	// One per engine: the editor canvas and the slide show each have their own,
	// and a singleton registered as an instance is given to only one of them.
	qmlRegisterSingletonType<present::app::MarkupHelper>(
		"Present.Text", 1, 0, "Markup",
		[](QQmlEngine*, QJSEngine*) -> QObject* { return new present::app::MarkupHelper; });

	present::core::Presentation deck;
	addTemplates(deck);
	addRobsPresentation(deck);

	QCommandLineParser parser;
	parser.setApplicationDescription(QStringLiteral("Slide shows for technical talks."));
	parser.addHelpOption();
	parser.addVersionOption();
	QCommandLineOption const replay(
		QStringLiteral("replay"),
		QStringLiteral("Start the slide show and replay an input recording into it (see Show > Replay Recording)."),
		QStringLiteral("file"));
	parser.addOption(replay);
	QCommandLineOption const inWindow(
		QStringLiteral("window"),
		QStringLiteral("Start the slide show in a window (see Show > Start Slide Show in a Window); "
					   "with --replay, replay into it."));
	parser.addOption(inWindow);
	parser.process(app);

	present::app::MainWindow window(&deck);
	window.show();
	// Once the editor is up, as if picked from the menu.
	if (parser.isSet(replay))
	{
		QTimer::singleShot(
			0, &window, [&] { window.replayFile(parser.value(replay), parser.isSet(inWindow)); });
	}
	else if (parser.isSet(inWindow))
	{
		QTimer::singleShot(0, &window, [&] { window.startSlideShowInWindow(); });
	}
	return QApplication::exec();
}
