# Guide for AI agents working on `present`

This file is for AI coding agents. It records what the project owner has
asked for, the decisions behind it, and how to work in this repo without
repeating past mistakes. Humans should start with [README.md](README.md).

**Keep this file current.** When a feature is added or a requirement changes,
update the matching section in the same change. Record the requirement, the
decision, the reason, and where the code lives. Ideas that are planned but
postponed go in [docs/future.md](docs/future.md), not here; link to them.

---

## 1. What the project is

`present` is a cross-platform (Windows, macOS, Linux) slide-show tool in C++20
with Qt 6 (6.12 in use). Its targets are technical talks and presenting over
video meetings: live screen capture, video with a virtual mic and camera, code
walkthroughs, and audience viewing from phones. It is also a **proving ground**
for C++/Qt/CMake skills, so code and build files should explain themselves.

The owner writes requirements as short prose, then reviews them on screen.
Expect follow-ups that refine what you built. Their stated preferences:

- **Brevity in authoring syntax.** Short forms like `"1: 23-24 | 3: 27-34"`
  are preferred over verbose structures.
- **Flexibility.** "The more flexible, the better", for templates especially.
- **Styling as an extension** that hooks into a style system, not hard-coded
  in one widget (see `CodeStyle.qml`, "Deck styles" in future.md).
- **Plan ahead in docs.** When asked to "plan for" something, add it to
  docs/future.md with where it would hook in, and leave seams in the code
  (e.g. `Slide::entranceTransition` exists but isn't played yet).

## 2. Architecture in one screen

| Module | Library | Role |
|---|---|---|
| `src/core` | `present_core` | Document model. **QtCore only**, so it can be tested without a GUI. Colours are strings, rects are `PageRect`. |
| `src/capture` | `present_capture` | Live screen, window and region capture (Qt Multimedia). |
| `src/media` | `present_media` | Video player, audio mixer (virtual mic), sound effects, virtual camera. |
| `src/code` | `present_code` | Code listings: loading (file or URL), HTML for QML, `CodeListingModel`. Also `DownloadCache` (local copies of PDFs from URLs). |
| `src/remote` | `present_remote` | Audience viewer: cpp-httplib (HTTP) + Qt WebSockets. |
| `src/vcam` | `present_vcam` | Windows Media Foundation virtual camera DLL. |
| `src/app` | `present` | Widgets editor + QML canvas, full-screen show, demo deck in `main.cpp`. |
| `tests` | `present_tests` | GoogleTest, one executable; each TEST is a CTest test. |

Key flows:

- **`Presentation`** (a `QAbstractListModel`) holds `Slide` values and a
  dictionary of `SlideTemplate`s keyed by string.
- **`SlideNavigator`** holds the current slide and step. The editor, the show
  and remote viewers all bind to the one instance, which keeps them in sync.
  It turns core data into `QVariantMap`/`QVariantList` for QML
  (`look`, `bulletLists`, ...).
- **`SlideView.qml` is the only slide renderer.** The editor canvas
  (`QQuickWidget`) and the show (`QQuickView`, `SlideShowWindow`) both use it,
  so the editor shows what the audience sees. **They are two separate QML
  engines.** Anything shared with QML must work in both. Register singletons
  with a per-engine factory (`qmlRegisterSingletonType`), never
  `qmlRegisterSingletonInstance`, which gives the object to only one engine.
  That once broke typed-in bullets in the show only.
- One capture session and one video player are shared by every view of the
  current slide. Frames fan out to each registered `QVideoSink`.
- **The page** is a fixed-aspect page, 1920×1080 "page pixels", letterboxed
  on other display shapes. Element placement is a `PageRect` in fractions of
  the page. Font sizes are in page pixels.
- **There is no file format yet.** The demo deck is built in C++ in
  `src/app/main.cpp`. Authoring features are C++ APIs with short-form parsers.
  Where the editor UI doesn't cover a feature yet, future.md says so.

## 3. Features and requirements so far

Each entry lists what was asked, what was decided, and where it lives.

### Slides and layout
- A slide is a plain value type (`core/Slide.h`): title, subtitle, body,
  notes, template key, an optional chapter start, an optional entrance
  transition, optional capture and video, and lists of code listings and
  bulleted lists. It is copyable and comparable (`operator== = default`).
- Element bounds are page fractions (`PageRect`), so layouts don't depend on
  resolution.

### Slide templates (`core/SlideTemplate.h`)
- **Asked:** a deck-level dictionary of templates, with each slide referencing
  one by key. A template chooses fonts, title/subtitle/body placement,
  repeated background elements (shapes, images, text), footer on/off, colours
  and backgrounds. "The more flexible the better."
- **Built:** `SlideTemplate` with:
  - `Background` (colour, gradient, image with a fit mode).
  - `TextBox`es for title, subtitle and body, each with bounds, a `TextStyle`
    and visibility.
  - `decorations` (behind the content) and `overlays` (above it). Each is a
    `Shape`, `Picture` or `Label`.
  - A three-part `Footer`.

  Placeholders such as `{slide}`, `{count}`, `{title}` and `{steps}` are filled
  in per slide and step. `Presentation::templateFor()` falls back from the
  slide's key to the deck default, then to the built-in look. The editor's
  Slide panel has a Template combo box.
- Text shrinks to fit its box, down to `minimumScale`. With no font family
  set, QML uses `Qt.application.font.family`. An empty family on Windows
  renders as bitmap "MS Sans Serif".
- **Backdrops** (asked: a box behind text with colour and opacity, to quiet a
  busy background while letting it show through). This is `Backdrop`, part of
  `TextStyle`: colour, opacity, padding, corner radius, border, and
  `fitToText` (hug the lines rather than fill the box). Drawn by
  `TextBackdrop.qml`. The demo "title" template puts backdrops on every title
  slide element.
- **Logo and sponsors** (asked: a main logo for the presenter on every slide,
  top right; and a title-slide area for affiliate and sponsor logos, labelled
  "Sponsored by", that does *not* carry through to other slides).
  - The deck holds a `Branding` (`core/Branding.h`): the presenter's name
    (the `{presenter}` placeholder), a logo, and a list of `Sponsor`s, each
    with a name and a logo. Get and set it with
    `Presentation::branding()` and `setBranding()`.
  - Templates decide where those go, with two decorations:
    - `Logo` shows the deck's logo in its bounds.
    - `Sponsors` is a label (placeholders allowed) over a row of equal cells,
      one contain-fitted logo per sponsor. A sponsor without a logo, or whose
      logo won't load, shows its name instead.
  - Each has an optional `Panel` (a `Backdrop` whose padding is inside), such
    as white behind dark logos on a dark slide.
  - Either decoration is dropped when the deck has nothing for it. "Title
    slide only" works by putting `Sponsors` in the title template alone.
  - **Why the deck and not the template:** one template can serve decks with
    different logos.
- **Notice for attendees** (asked: a persistent note in the footer, "Ask
  questions in Discord: https://discord.gg/D8pAC87Nnd").
  - It's `Branding::notice`, shown wherever a template's text uses the
    `{notice}` placeholder (passed through `PlaceholderValues::notice`).
    It's on the deck, like the logo, so it's set once per event.
  - Demo: "content" (and its copies "code" and "busy") put it in the
    footer's centre at 28 px. To make room, the left part is the chapter
    alone. "title" now has a footer that shows only `{notice}`, on the
    right (sponsors are bottom left), on a dark `fitToText` backdrop. This
    matters because the title slide stays up during the social hour before
    the talk.
- Demo templates are in main.cpp: "title", "content" (the default), "code",
  "quote", "busy" and "curtain". "quote" is "content" with the body centred
  both ways, larger and italic (asked: a way for a slide to centre its text;
  alignment is per template, as a slide can't override a style yet). It's
  used by "Interviews and Job Advancement". Every one but "curtain" shows the deck logo
  (Chicago C++, from `assets/`). "title" also has the large logo and the
  sponsors area.
  - "curtain" is just `assets/curtains.jpg`: no text, logo or footer. It
    fades in over 1.5 s. The demo's second slide uses it, so the title
    fades into the curtain, and "Slideshows Suck" opens it with a 2.2 s
    split down the middle. The split plays `src/app/demo/swoosh.wav`
    (asked: "a swoosh as the curtains open", part of the transition). It
    was synthesized by `scripts/make_swoosh.ps1`: band-passed noise whose
    loudness and pitch follow the InOutCubic speed of the halves, so it
    swells to the middle of the move. Pass `-Seconds` to match another
    `durationMs`.
- Background images decode at the size they're shown (`sourceSize`, which
  keeps the crop for "cover"), not their own size. The 7001×4001 curtain
  photo would otherwise be about 110 MB per engine, and slow enough to
  decode that a fade would start without it.

### Steps (`core/Steps.h`)
- **Asked:** step through elements within a slide. For code, show each step's
  highlight; other elements later.
- **Decided: "hold last state."** An element shows the latest state whose
  step is ≤ the current step (`stateAt()`). Step 0 is the slide as first
  shown. Step numbers are the author's own; `Slide::steps()` gathers every
  positive number from all elements, sorted and unique. A new element type
  that has steps must be added to `Slide::steps()`.
- Navigation: next/previous move through steps first, then slides. Going back
  onto a slide lands on its last step. `stepIndex`, `stepCount` and `step` are
  on the navigator. The footer can show steps (`{steps}`), and the
  speaker-notes title shows "Step n / m".

### Speaker notes (`core/SpeakerNotes.h`)
- Never sent to the audience.
- **Asked:** anchors. A line starting with `[n]` marks the notes for step n.
  The notes panel highlights and scrolls to the current step's section.

### Code listings (`core/SourceCode.h`, `src/code`, `CodeView.qml`)
The owner's spec for this "source control widget":
- Code comes from a file, a URL or inline text.
- Syntax highlighting uses our own lightweight highlighter
  (`core/SyntaxHighlighter`). **The owner chose "own lightweight"** over a
  dependency; KSyntaxHighlighting is in future.md.
- Optional line numbers and file name, both toggleable.
- Hidden line ranges fold behind a clickable bar. A highlight inside a hidden
  range opens it.
- Highlights by step, in short syntax: `highlights(u"1: 23-24 | 3: 27-34")`.
  A step without a number follows the previous one, and `all` and `none` are
  allowed. **Brevity was requested explicitly.**
- Unhighlighted lines are dimmed. **Asked as an extension hooked into a style
  system**, so it lives in the `CodeStyle.qml` singleton
  (`dimUnhighlighted`, `dimOpacity`).
- Highlight changes animate (`CodeStyle.animationMs`).
- Font size shrinks to fit between `maxFontSize` and `minFontSize`. Below the
  minimum, scroll bars appear and each step scrolls its highlight into view.
- Future (in future.md): code anchors in comments instead of line numbers,
  animating between code versions, a deck style format.

### Bulleted lists (`core/BulletList.h`, `BulletListView.qml`)
- **Asked:** a bulleted-list element that is one list whose bullets appear at
  steps. HTML-level font and colour markup overrides the template. Each step
  has a transition: slide in from top, left, right or bottom, fade in, or
  "typed" in character by character. More transitions and slide-to-slide
  transitions are planned (future.md "Transitions").
- **Short form:** `bullets(u"...")`:
  - One bullet per line; blank lines are skipped.
  - Indent is 2 spaces or a tab per level. A leading `- `, `* ` or `• ` is
    optional.
  - `[n]`, `[kind]` or `[n kind]` set the step and the transition. `[0]`
    means shown from the start. Otherwise each bullet comes at the previous
    step + 1.
- A list defaults to the template's body box and body style. It has per-level
  markers, a marker colour, spacing and indent.
- Text is Qt RichText, so `<b>`, `<i>`, `<font color=...>` and similar work.
  Typing counts visible characters only (`core/Markup.h`: tags are kept and
  an entity counts as one character), exposed to QML as the `Markup` singleton.
- Transitions play only on a forward step. Arriving at a slide or going back
  shows the end state at once. Hidden bullets keep their space, so the list
  doesn't reflow or rescale as bullets arrive.

### Transitions (`core/Transition.h`)
- `Transition{kind, durationMs, charactersPerSecond, delayMs, sound,
  splitAt, soundVolume, soundDelayMs}`. The kinds are none, fade, left,
  right, top, bottom, type, slam, pop and split. Short names are used in
  brackets.
  - **slam:** scales down from much bigger, accelerating (InQuad), and stops
    with a short jolt.
  - **pop:** grows from small with an overshoot (OutBack).
  - **split** (asked: a red curtain opening from the middle, and "a generic
    transition" for it): for whole slides. The *outgoing* slide splits at
    `splitAt` (a fraction of the page width from the left edge; default 0.5).
    The left half slides off to the left and the right half to the right,
    uncovering the new slide behind them. Easing is InOutCubic.
  - Bullets, impact items and whole slides play all of them, except split,
    which bullets and impact items play as a fade.
- **Sound** (asked with impact lists: "the transition should include a
  sound effect file it plays as it shows"):
  - It plays only when the transition plays, i.e. on a forward step or
    move.
  - `soundDelayMs` counts from when the movement starts. For a slam, set
    it a little under `durationMs`, because output lags about 50 ms.
  - Played by `media::SoundEffects`: each file is decoded once with
    `QAudioDecoder` into a shared `Clip`. Plays go to the default speakers
    (through a private `AudioMixer` with no mic) **and** into the Audio
    Mixer, so the meeting hears them too, at the video level.
    `AudioMixer` mixes them as `Voices`, which **sum** overlapping sounds;
    the video FIFO would have queued them one after another.
  - **Two engines, one sound:** both the editor canvas and the show run
    the transition. `SlideView.soundsEnabled` is turned off on the editor
    canvas while the show is visible (`MainWindow::
    slideShowVisibilityChanged`), so each sound plays once.

### Image displays (`core/ImageDisplay.h`, `ImageDisplayView.qml`)
- **Asked:** visuals to go with bullets. A bullet can reference an image,
  and a new image-display widget on the slide swaps to the image of each
  bullet as it's revealed, cycling through visuals per bullet.
- **Bullet side:** `Bullet::image` (a `QUrl`).
  - Short form: fields after a `|`, as impact lists have, e.g.
    `[left] Frequent slide duplication | image: duplication.svg`. `\|` is a
    literal pipe, and unknown fields are warned about and ignored.
  - An absolute path becomes a file URL (so `C:/...` isn't read as scheme
    "c"). A URL keeps its scheme. Anything else stays a relative URL.
- **Display side:** `Slide::imageDisplays`, each an `ImageDisplay`:
  - `bounds`: default `kDefaultBounds`, the right of the page. Pair it with
    `BulletList::bounds = ImageDisplay::kBulletsBeside`.
  - `fit`, and `image` (shown before any picture).
  - `list`: restrict to one bullet list; default all lists.
  - `folder`: relative pictures resolve against it.
  - `change`: the transition, default fade 450 ms.
  - `panel`: a `Backdrop`, padding inside.
- **Rule: "hold last state".** `imageAt()` gives the picture of the bullet
  with the highest step ≤ the current step that has one. Of two at the
  same step, the later one wins. A bullet with no picture leaves the
  previous one up.
- **QML:** `navigator.imageDisplays` (NOTIFY `lookChanged`, which also
  fires on steps) carries each display's `image` for the current step.
  `ImageDisplayView` keeps two `Image` layers:
  - On a forward step it loads the new picture, *waits for it to load*,
    then plays the change. The new picture comes in by fade, slides in from
    a side (clipped to the box), or pops (other kinds fade), while the old
    one fades out.
  - Going back, or arriving at the slide, cuts, like bullets.
  - "Forward" is the same slide with a higher `stepIndex` than when it
    last looked.
- **Demo:** "Slideshows Suck" has a picture per bullet: hand-made SVGs in
  `src/app/demo/slideshows-suck/` on a white card. They're placeholders the
  owner may replace. The "Next Steps" chapter at the end (three slides,
  from the owner's outline) does the same with `src/app/demo/next-steps/`.
- **SVG traps (Qt SVG, Tiny 1.2):** `<use>` needs `xlink:href` (with the
  xlink namespace declared), not plain `href`; `clipPath` is ignored, so
  keep shapes inside their bounds by hand; check text fits, since fonts
  fall back to the default sans.

### Impact lists (`core/ImpactList.h`, `core/ItemTemplate.h`, `ImpactListView.qml`, `ItemCard.qml`)
- **Asked:** a list like bullets, but each item displays "with impact".
  The example: viewers' comments, each drawn like a comment on its
  platform, thunking onto the screen and spattered around it. It needed:
  1. a display template for one item, which is particular to a slide
     element, not a whole slide;
  2. a position, scale and rotation per item;
  3. a sound effect with the transition.
  The owner asked for a general name, so it's "impact list", not
  "comments".
- **Item templates** (`ItemTemplate`):
  - The deck keeps them in a dictionary, `Presentation::itemTemplates()`,
    set with `setItemTemplate`. `itemTemplateFor(key, fallbackKey)` falls
    back to a built-in plain card showing `{text}`.
  - A template is a box (size in page px, background, border, radius,
    `Shadow`) plus `parts`, the same `Decoration` types as slide templates
    with bounds in fractions **of the box**.
  - Parts use `{field}` placeholders, filled per item by `expandFields`
    and `withFields`: label text and colours, shape fill and stroke, and
    picture locations. A field holding a path becomes a file URL.
  - A missing field uses `defaults[name]`, else stays empty.
    `{name:n}` gives the first n characters, e.g. `{author:1}` for an
    avatar initial.
  - The template also holds the default `transition` for its items.
- **Items** (`ImpactItem`): fields, step, optional position (centre, page
  fractions), optional rotation, scale, optional full transition, optional
  `kind` override (keeps the template's timing and sound) and an optional
  per-item template key.
- **List** (`ImpactList`): items, templateKey, `area`, `maxRotation`,
  `seed`, and a list-wide `scale`.
- **Scatter:** items without a position or rotation get one from
  `scatter()`. It's a grid of about one cell per item, **cells shaped like
  the items** (wide cards: fewer columns), taken in a seeded Fisher-Yates
  order and jittered within the cell. It's deterministic, so the editor
  and the show agree.
  - Square cells buried early cards under later ones, which is why the
    cells follow the item shape.
- **Short form** `impacts(u"...")`, one item per line:
  - `name: value` fields separated by `|`; the unnamed part is `text`, and
    `\|` is a literal pipe.
  - Brackets take `[step kind @x,y rDeg xScale]`.
  - A field name is one word followed by ": ", so "12:30" and "https:"
    stay text.
- **Rendering:** `navigator.impactLists` gives each item `x, y, rotation,
  scale, step, transition, card`. `ImpactListView` places each centred,
  with later items on top, and follows bullets' rules: transitions and
  sounds only on a forward step, end state at once otherwise, and a
  Repeater with an int model. `ItemCard` draws the box with a
  `MultiEffect` shadow (QtQuick.Effects) and the parts through
  `Decoration.qml`.
- `Slide::impacts` is included in `Slide::steps()`.
- **Demo:**
  - The "comment" item template in main.cpp: avatar circle with initial,
    name, handle · time, text, ♥ likes.
  - The "Gaining Experience" slide (chapter "Why present", after
    "Slideshows Suck"): comments slamming in with
    `src/app/demo/thunk.wav`. The owner tuned the sound to
    `soundDelayMs = 460`, timed by ear.
  - The thunk is synthesized by `scripts/make_thunk.ps1` (no third-party
    audio).
- There's no editor UI yet (code only), like bullets; see future.md.
### Slide transitions (`SlideView.qml`)
- **Asked:** slides coming on by sliding in from the left, right, top or
  bottom, or fading in, using the same concepts as bullet transitions. More
  kinds will follow.
- **Setting it:**
  - `SlideTemplate::transition` is the default for every slide using the
    template.
  - `Slide::entranceTransition` (a `std::optional`) overrides it per slide.
    An explicit `None` turns the template's off.
  - `Presentation::entranceTransitionFor()` resolves the two, and the
    navigator exposes the result as `entranceTransition`.
  - The editor's Slide panel has a Transition combo box. Its first item is
    "Template's (…)".
- **Behaviour:**
  - It plays only when moving **forward** onto another slide. Going back,
    jumping to an earlier slide, or stepping within a slide cuts.
  - Moving again mid-transition cuts too, because the snapshot would be out
    of date.
  - `type` plays as a fade for a whole slide.
  - `split` is the one kind where the old slide moves rather than the new
    one. The stage stays still, and two clipped `ShaderEffect`s draw the
    frozen `lastPage` texture as halves above it (the `split` item at the
    end of `SlideView.qml`). It's still an *entrance* transition, set on
    the slide being uncovered.
  - It plays in the editor canvas and in the show, since both use the same
    `SlideView`.
- **How it works:**
  - A `ShaderEffectSource` (`lastPage`) sits behind the page and stays live.
  - On a move, `slideMoved()` sets `live = false` before the next frame, so
    it keeps the outgoing slide. The new page, on a `stage` item, then fades
    or translates in over it.
  - Tracking which slide was showing uses `currentChanged` plus
    `Qt.callLater`, because `navigated` alone missed the first move, and
    inserted slides shift the index without a move.

### Chapters and the footer's progress bar (`core/Chapter.h`)
- **Asked:** "Chapters", groups of consecutive slides on one topic. The
  footer shows a bar from the left whose length is the share of the
  chapter's steps shown so far. Each chapter has its own colour, so you can
  see at a glance which slides belong together and how far through a topic
  the talk is.
- **Membership:** a slide whose `Slide::chapter` is set *starts* a chapter,
  which runs until the next slide that starts one. Slides before the first
  chapter are in none, and show no bar.
  - **Why mark starts rather than list ranges:** inserting, removing or
    moving slides can't leave a range pointing at the wrong slides.
  - **The same title continues** (`Presentation::startsChapter`): a slide
    whose chapter has the same non-empty title as the chapter in effect
    before it continues that chapter. The owner writes `.chapter` on every
    slide of a chapter, which used to make each slide a one-slide chapter.
    Only the first slide's `Chapter` counts (colour, index). Untitled
    chapters still each start their own.
- **Progress** (`Presentation::chapterAt(row, stepIndex)` → `ChapterProgress`)
  counts *step positions*: a slide is its steps + 1. So every "next" moves
  the bar, and the bar is full on the chapter's last step of its last slide.
- **Colour:** the chapter's own `Chapter::color`, else
  `Presentation::chapterColors()[(number - 1) % size]`. The default palette
  is `defaultChapterColors()` (8 colours that read on light and dark).
- **Look:** `Footer::chapterBar` (`ChapterBar`) in the template: visible,
  bounds (page fractions, default a full-width strip along the bottom edge),
  trackColor, opacity, cornerRadius and animationMs. It's drawn only when
  the footer is, so the title template, which has no footer, shows no bar.
- **QML:** `navigator.chapter` (a map: number, count, title, color,
  firstSlide, lastSlide, position, positions, fraction), drawn at the end
  of `SlideView.qml`. Within a chapter the bar animates to each new step.
  Entering another chapter jumps, so the bar doesn't shrink across a
  colour change.
- **`{chapter}`** placeholder: the chapter's title. The demo footer's left
  part is just "{chapter}", which leaves the middle for `{notice}`.
- **Deck-wide dependency:** a slide's chapter progress depends on other
  slides. The navigator therefore emits `lookChanged` on rows inserted or
  removed and on `dataChanged` for *any* row, not only the current one.
  This also keeps `{count}` current.
- **Editor:** the Slide panel's Chapter box sets the title of the chapter
  this slide starts. Clearing it makes the slide continue the previous
  chapter. The placeholder text names the chapter being continued. The box
  only changes `chapter` when its text changed, so editing other fields
  keeps an untitled chapter started in code.
- **Demo chapters:** "Why present", "Features", "Choices" and "Next Steps".
  The title slide and the curtain are in no chapter.

### Chapter index (`core/Chapter.h` `ChapterIndex`, `ChapterIndexView.qml`)
- **Asked:** a slide that lists the chapter's sub-topics, with that list
  staying on the following slides of the chapter and highlighting the
  current one, for visual continuity. Shown on "Features" first. The owner
  called the first slide the "index slide".
- **Decided (owner's picks):**
  - The index is large on the index slide and glides into a column on the
    left for the rest of the chapter.
  - Same-titled chapters merge (above), so the chapter defines the index's
    slides without linking each slide by hand.
- **Model:**
  - `Chapter::index` (`std::optional<ChapterIndex>`) on the chapter's
    first slide. It holds `bounds` (the column), `openingBounds` and
    `openingSize` (the index slide), `style`, `highlightColor` (empty: the
    chapter's colour), `highlightTextColor`, `cornerRadius`, `panel`
    (padding inside), `animationMs` and `listsOpeningSlide`.
  - Entries are the chapter's slides' titles, except the first (it's the
    index). `Slide::indexLabel` gives a shorter label, and an empty label
    leaves a slide out.
  - `Presentation::chapterIndexAt(row)` gives a `ChapterIndexState`:
    entries, `current` (-1 on the index slide), `opening`, chapter number
    and colour. The navigator exposes it as `chapterIndex`.
- **Rendering:** `SlideView` draws `ChapterIndexView` *above* the page and
  the split overlay, in the page's coordinates. It isn't in the page or
  the `lastPage` snapshot, so slide transitions move content under it while
  it stays put.
  - Between slides of its chapter it glides (box, font size, highlight
    row; InOutCubic, `animationMs`), both forward and back.
  - It fades in on a forward move into the chapter and out on one out of
    it; going back cuts.
  - It animates imperatively and ignores refreshes with the same data, so a
    step within a slide doesn't disturb a glide.
  - The panel hugs the rows, and rows are at most 1.9× the font size tall.
  - Long labels shrink to the column's width (`HorizontalFit`), then elide.
- **Content must keep clear of the column:** element bounds are page
  fractions, so the Features slides were moved right (x ≥ 0.24), and the
  "busy" template's body box was moved too (only that slide uses it).
- Ideas for later are in future.md, "Chapter index".

### Live capture (`core/ScreenCapture.h`, `src/capture`)
- A slide can mirror a screen, a window or a region live. The source can be
  changed from a button on the element, in the editor or during the show.
- A source is stored as a description (screen name, window title, region),
  not an OS handle, and is matched again when shown. Window titles match
  loosely.
- An X11 multi-monitor workaround crops the virtual desktop
  (`screenAreaInFrame`). Wayland limits are in future.md.

### Video (`core/Slide.h` `Video`, `media/VideoPlayer`)
- A file or a direct media URL; page URLs such as YouTube don't play.
  Options: autoplay, loop, and `startSeconds` (start time, clamped to the
  length).
- In the show, K or P plays and pauses.

### Web pages (`core/WebPage.h`, `WebPageView.qml`, `WebSurface.qml`)
- **Asked:** a slide element showing a live web page from a URL, with
  "1st class support" for Compiler Explorer (godbolt.org) links, which are
  special in this community. The demo link is
  https://godbolt.org/z/v943eTea4. **The owner chose Qt WebEngine**
  (a real Chromium in the slide) over a screenshot or a native rendering.
- **Model:** `Slide::webPages`, each a `WebPage`:
  - `url` and `bounds` (default `kDefaultBounds`);
  - `zoom` (0 means automatic: `effectiveZoom()` gives 1.4 for Compiler
    Explorer, so code reads from the back of the room, else 1);
  - `interactive` (click and type into the page) and `showAddress` (the
    caption bar).
  - `site()` recognises a site: "godbolt" for godbolt.org,
    compiler-explorer.com and their subdomains. A recognised site gets
    its own look: a dark frame and a green "CE" badge with the site's
    name. New sites go there.
  - `shortAddress()` drops the scheme and "www." for the caption.
  - `navigator.webPages` (NOTIFY `lookChanged`) carries `toVariant()`.
- **QtWebEngine is optional.** It's large and absent from some Qt
  installs:
  - `dependencies.json` lists it in `optional_components` and its aqt
    modules (qtwebengine, qtwebchannel, qtpositioning).
  - `PresentDependencies.cmake` sets `PRESENT_HAS_WEBENGINE`.
  - Only then is `WebSurface.qml` (the `WebEngineView`) built in and
    `Qt6::WebEngineQuick` linked. `main.cpp` calls
    `QtWebEngineQuick::initialize()` before `QApplication`.
  - Without it, `WebPageView` shows a placeholder with the address. Both
    QML roots get `webEngineAvailable` from C++.
  - `setup_deps.py` matches aqt modules by the name before `@`, because
    WebEngine is offered as `qtwebengine@6.140.0` for Qt 6.12.1.
- **Keyboard in the show:** while a web page has focus
  (`SlideView.webHasKeyboard`, which walks up from the active focus item
  looking for `isWebSurface`), the single-key shortcuts go to the page so
  the presenter can type code. Esc, PgUp and PgDown (clickers) still work,
  and clicking the slide outside the page takes the keys back. Moving to
  another slide also takes focus back to the show.
  `focusOnNavigationEnabled` is off so loading a page doesn't steal focus.
- **Slow in debug builds:** the debug Chromium takes about 30–45 s to
  bring Compiler Explorer up fully, and the editor canvas and the show
  each load the page (two engines). The `windows-optimized` build
  (section 6) had it fully up within 5 s, so present from that.
- **Demo:** "Compiler Explorer" in the Features chapter, after "Code
  Walkthrough", with the "code" template.

### PDF documents (`core/PdfView.h`, `code/DownloadCache`, `PdfPageView.qml`, `PdfSurface.qml`)
- **Asked:** show a PDF on a slide, "scrolled to a particular page
  offset". The demo is WG21 paper P2971R3 from open-std.org. **Chose Qt PDF**
  (`QtQuick.Pdf`, PDFium without the rest of Chromium) over WebEngine's PDF
  viewer: no viewer chrome, exact placement, and steps.
- **Model:** `Slide::pdfViews`, each a `PdfView`:
  - `source` (a file or an http(s) URL) and `bounds`;
  - `pages`, by step, from the short form
    `pdfPages(u"1 | 1 .1,.4,.8,.13 | 2 top | 11 top")`. A part is
    `[step:] page [where]`, where `where` is nothing (whole page), `top`,
    `bottom`, `@y` (fit width from y down the page) or `x,y,w,h` (a region,
    fitted whole).
  - **Unlike highlights, the first unnumbered part is step 0**, so a
    view's first part is what the slide opens on.
  - `change` (default fade, 600 ms), `showCaption` and `caption`.
  - `pdfPageAt()` holds the last state, and `Slide::steps()` includes the
    pages.
  - `paperNumber()` recognises committee papers (`p2971r3.pdf` gives
    "P2971R3", N papers too); the caption gets a "WG21" badge, the number
    and the PDF's own title.
  - The navigator's `pdfViews` property gives the state for the current
    step.
- **Downloads:** `code::DownloadCache` (in present_code, beside
  `CodeLoader`) keeps a URL's copy in `<CacheLocation>/downloads`
  (`<hash>-<file name>`, written with `QSaveFile`). It's kept between runs,
  so a deck works offline once it has been shown. MainWindow owns one and
  gives it to both QML roots as `downloads`, so each document downloads
  once.
- **Qt PDF is optional,** like WebEngine: `PdfQuick` in
  `optional_components`, `qtpdf` in the aqt modules, `PRESENT_HAS_PDF`.
  `PdfSurface.qml` (the only file importing `QtQuick.Pdf`) is built only
  with it, and the roots get `pdfAvailable`.
- **Rendering (`PdfSurface.qml`):**
  - A region is fitted whole, or fit width is clamped to the page's bottom.
  - A forward step on the same page pans and zooms (InOutCubic). Another
    page comes in with the change transition. Going back or arriving cuts.
  - **A sheet on screen is never re-rendered.** PDFium renders in the
    background, and an image being re-rendered shows nothing meanwhile, so
    there are two sheets. New pages, and a sharper copy after a zoom, render
    on the hidden one and take over when ready.
  - Traps met:
    - Read the step's data in functions, not readonly bindings:
      `onPdfChanged` ran before bindings on `pdf` updated, and showed the
      step before.
    - The sheet's `status` must be an `alias`: a copied property lagged
      inside `onStatusChanged`.
    - `doc.title || ""` made qmlcachegen emit code that trips MSVC C4702
      (warnings are errors in CI).
- **Demo:** "Papers and PDFs" after "Compiler Explorer". It opens on page 1
  whole, zooms into the abstract, then shows page 2's "Table 2", then page
  11's example of code the new `=>` token breaks.

### Virtual microphone and camera (`media/AudioMixer`, `media/VirtualCamera`, `src/vcam`)
- **Mic:** the Audio Mixer dock mixes the presenter's mic with the video's
  audio into a virtual cable's input (VB-Cable on Windows, a PipeWire null
  sink on Linux, BlackHole on macOS), so meeting apps hear both. Setup is in
  docs/virtual-devices.md.
- **Camera:** the video goes to a virtual camera named "present" at full frame
  rate. Windows 11 only, via Media Foundation. Install once with
  `scripts/register_vcam.ps1` (as admin); re-run it when `src/vcam` changes.

### Remote viewing (`src/remote`)
- Audience browsers on the same network get the title, body and a capture
  still (refreshed every second) over HTTP and WebSockets. **Speaker notes are
  never sent.** Templates, steps, bullets, code and video are not sent yet
  (future.md).

### The show (`SlideShow.qml`, `SlideShowWindow`)
- F5 starts it full screen; Shift+F5 in a window (below). Esc or Q ends
  it, including from the editor.
- Next: Right, Down, Space, PgDown or N. Previous: Left, Up, Backspace or
  PgUp. Home and End go to the first and last slide.
- Keys are window-wide `Shortcut`s. Buttons on slide elements use
  `focusPolicy: Qt.NoFocus`.
- **Requirement:** the show must always be cancellable. An earlier bug let
  element buttons take keyboard focus.
- **Requirement:** closing the editor (main window) closes the whole app.
  The show is a top-level `QQuickView` with no parent, and Qt quits only
  when the last window closes, so an open show used to keep the app
  running. `MainWindow::closeEvent` closes the show (which finishes its
  recording as usual) and calls `QCoreApplication::quit()`. The destructor
  then deletes the show.
- **Windowed show** (asked: present to Zoom/Meet/Teams with only one
  screen, sharing the slides while the screen shows the editor and notes).
  - Show > "Start Slide Show in a Window", Shift+F5, or `present --window`
    (with `--replay`, the replay runs in the window). It's
    `SlideShowWindow::showInWindow`: an ordinary window titled
    "present: slide show", which is what the meeting app lists to share.
  - Its place and size are remembered (`show/windowGeometry`), if still on
    a screen; otherwise 1280×720 centred on the editor's screen.
  - It keeps drawing while covered, so the meeting sees it live behind the
    editor (checked: it stepped to 5/5 under the editor). **Not while
    minimised:** Qt stops rendering a window that isn't exposed, so the
    meeting would see a frozen slide. The status bar warns when that
    happens.
  - **Driving it from the editor:** Show > Next and Previous (PgDown/Right,
    PgUp/Left; clickers send PgDown/PgUp) are enabled only while a show is
    visible, so the arrows keep their usual jobs otherwise. A focused text
    box still takes the arrows. They work for the full-screen show too.
  - Other ways (virtual monitor, slides through the virtual camera) are in
    future.md, "Presenting to a video meeting from one screen".

### Show input recording and replay (`core/InputRecording.h`, `app/InputRecorder`, `app/InputReplayer`)
- **Asked:** when a slide show starts, capture the presenter's input (mouse
  moves, key presses, button presses, ...) to a structured file, and be able
  to replay that file, injecting the events back into a running present.
- **Format:** JSON Lines, one object per line, written and flushed as it goes.
  The first line is a header: format "present-input", version, window size,
  and the starting slide and step. Each other line is an event with `t` in
  ms since the start.
  - Positions are page fractions (`x`, `y`, mapped through the letterbox),
    plus the window's own pixels (`wx`, `wy`) for reference.
  - `navigated` lines record where the show went. They aren't replayed;
    replay compares them with where it ends.
  - The format is documented at the top of `InputRecording.h`, with a version
    number for future changes.
- **Recording:**
  - On by default. Toggled with Show > "Record Input During Shows", saved in
    QSettings as `show/recordInput`.
  - Files are `show-<date>-<time>.jsonl` in
    `<AppLocalData>/recordings` (`%LOCALAPPDATA%\ChicagoCpp\present\recordings`
    on Windows). Show > "Open Recordings Folder" opens it.
  - It's an **application** event filter that keeps the show window's events.
    The window alone misses keys: the show's keys are QML `Shortcut`s, and a
    key a shortcut takes never reaches the window as a KeyPress.
  - So key presses are recorded from the `ShortcutOverride` event, which Qt
    sends to the focus item first. The KeyPress that follows (same key and
    timestamp) is skipped.
  - Only spontaneous events count, so Qt Quick re-sending an event to an item
    isn't recorded twice.
- **Slide times** (`core/SlideTimes.h`):
  - **Asked:** a second file per recording, listing when each slide was
    *first* reached, as CSV with a time column and a slide-title column.
    It's for listing a video's chapter times on YouTube. Start a new file
    each time the show starts.
  - It's written beside the input recording, with the same name ending
    `-slides.csv`: a `time,title` header, then the opening slide at
    `0:00`, then a row only the first time each slide is reached.
  - Times are YouTube chapter timestamps (`m:ss`, or `h:mm:ss` from an
    hour), rounded down to the second. They count from the show starting,
    like `t` in the input recording.
  - Titles are CSV-quoted only when needed. An untitled slide is written
    as "Slide n".
  - Slides are told apart by index, which is fine because the deck isn't
    edited during a show.
  - It's tied to "Record Input During Shows": no input recording, no slide
    times. Replays write neither.
- **Replay:**
  - From Show > "Replay Recording…" or `present --replay <file>`.
  - It goes to the recorded start and injects each event at its original
    `t`, on a clock that starts when the show window appears. That's the
    same moment the recorder's clock starts, so `t=0` means the same thing
    in both.
  - **Asked:** replay at wall-clock time, so that, for example, a video
    plays for as long as it did live before it's paused. Events are
    scheduled against that one clock rather than as gaps from the previous
    event, so delays don't add up, and a stalled event loop catches up.
    An earlier fixed 600 ms lead-in gave a video autoplaying on the first
    slide that much extra time.
  - Injection uses QtGui's exported `qt_handleMouseEvent`,
    `qt_handleKeyEvent` and `qt_handleWheelEvent`, the hooks QtTest uses.
    They take the full window-system path, so shortcuts, double-click
    detection and hover all work. They're declared in `InputReplayer.cpp`;
    **check their signatures when upgrading Qt.**
  - Positions are clamped into the window. Rounding once put an edge click
    0.004 px outside, and it was dropped.
  - A replay is never recorded.
  - The status bar reports how many events were replayed, and whether the
    show ended on the recorded slide and step.

### User preferences (`core/Preferences.h`)
- **Asked:** remember the chosen microphone, and generally use Qt's settings
  to keep user preferences between runs: microphone, camera, window position
  and size.
- **Built:** `core::Preferences` wraps `QSettings` (on Windows that's the
  registry, `HKCU\Software\ChicagoCpp\present`). **Every key lives there and
  is listed at the top of `Preferences.h`.** Nothing else reads or writes
  `QSettings`. Add new preferences there, with a test in `PreferencesTest.cpp`.
- What it keeps:
  - the mixer's microphone and output, its levels, and "Record Input During
    Shows";
  - where the windowed show was (`show/windowGeometry`, a `QRect`);
  - the editor window's geometry and its dock/toolbar state
    (`MainWindow::closeEvent` saves; the constructor restores, else uses
    1280×800). Docks and toolbars need an `objectName` for `saveState`.
- **Devices** are stored as a `PreferredDevice`: an id plus a name.
  - `nullopt` means never picked, so the system default applies. Empty id
    and name means the user picked "none".
  - `findPreferredDevice` matches by id, else by an *unambiguous* name (the
    same device on another USB port gets a new id). It doesn't guess between
    two devices with the same name.
  - **Why:** the old mixer saved whatever was selected after every device
    refresh, so a mic that was unplugged for a moment overwrote the user's
    choice with "(none)". Now the mixer saves only on the user's own pick
    (`QComboBox::activated`). A remembered device that's missing shows as
    "Name (not connected)" with a warning, and it's selected again when it
    comes back.
- **Camera:** present has no camera input yet (capture mirrors screens; the
  virtual camera is an output), so there's nothing to remember. When a
  camera source is added, store it as a `PreferredDevice` the same way.

## 4. Conventions

- **Style:** new files use tabs and Allman braces (`.clang-format`). Some
  older core files and tests use 4 spaces and K&R; match the file you edit.
- **Comments** explain *why* and give examples of the short syntaxes. Doc
  comments use `///`.
- **Core stays QtCore-only.** QML-facing conversion lives in
  `SlideNavigator` and `toVariant()` functions.
- **QML:**
  - Use a `Repeater` with an int model (`model: list.length`, delegate reads
    `list[index]`), so delegates and their running animations survive data
    refreshes.
  - Keep one renderer (`SlideView.qml`) for editor and show.
- **Tests:**
  - Every core feature gets GoogleTest coverage in `tests/core/...`, added to
    `tests/CMakeLists.txt`.
  - QtTest isn't linked, so there is no `QSignalSpy`. Count signals with
    `QObject::connect`.
- **Warnings are errors in CI** (`-DPRESENT_WARNINGS_AS_ERRORS=ON`, /WX on
  MSVC) on Linux, macOS and Windows. Known trap: an empty literal `u""` passed
  as `QStringView` triggers MSVC C4702 inside Qt headers. Use `QStringView()`.
- **Demo deck:** add a slide to `main.cpp` that shows off each new feature.

## 5. Workflow rules from the owner

- **Commit only when asked.** End commit messages with
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- **Never commit `assets/`** (large local demo media). Stage with
  `git add -A -- . ':!assets'`. Also leave stray build files like `vc140.pdb`
  out.
- The owner tests features on screen before they're committed. Sometimes they
  say to wait before checking something in.
- The owner may have `present.exe` running, which makes linking fail
  (LNK1168). Don't kill it. Build `--target present_tests`, or ask.

## 6. Building, testing and checking on Windows

- Build inside the MSVC environment:
  `cmd /c "\"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat\" >nul && cmake --build --preset windows-debug && ctest --preset windows-debug"`
- **Build presets** (asked: "an optimized release build option"):
  - `windows-debug` / `debug` are for development and CI.
  - `windows-release` / `release` are RelWithDebInfo: optimised, but
    debuggable.
  - `windows-optimized` / `optimized` are for giving talks: `Release` with
    `CMAKE_INTERPROCEDURAL_OPTIMIZATION` (LTO), no debug info. They share
    the hidden `optimized-base` preset, and the Makefile has
    `build-optimized`, `test-optimized` and `run-optimized` targets.
  - Each preset builds into `build/<preset>/`. windeployqt picks the
    matching debug or release Qt DLLs on its own.
- Visual checks: screenshot **only the app's own window** (`PrintWindow` on
  its handle), never the whole screen. The owner's desktop can hold private
  information. Animations can't be judged from stills, so check each step's
  end state and say what you couldn't verify.
- PowerShell traps:
  - Double-quoted here-strings turn backtick sequences into escapes, so
    prefer the Edit tool or `@'...'@`.
  - Write UTF-8 without a BOM.
  - A file restored with `Copy-Item` keeps its old timestamp, so Ninja won't
    rebuild it; touch it.
