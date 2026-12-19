#include <juce_audio_utils/juce_audio_utils.h>
#include "analysis.h"
#include <regex>

static juce::File sampleDir()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Image-Line/FL Studio/Audio/bleed2vst");
}

static juce::PropertiesFile& settings()
{
    static juce::PropertiesFile f ([] { juce::PropertiesFile::Options o; o.applicationName = "bleed2vst"; o.folderName = "bleed2vst";
                                        o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support"; return o; }());
    return f;
}

static juce::File ytdlp (juce::ChildProcess& proc)
{
    const auto bundled = analysis::findTool ("yt-dlp.exe");
    if (! bundled.getFullPathName().containsIgnoreCase ("Resources\\bin")) return bundled;
    const auto mine = settings().getFile().getSiblingFile ("yt-dlp.exe");
    if (! mine.existsAsFile() || bundled.getLastModificationTime() > mine.getLastModificationTime())
        bundled.copyFileTo (mine);
    const auto now = juce::Time::currentTimeMillis();
    if (now - settings().getValue ("ytdlpChecked", "0").getLargeIntValue() > 7LL * 24 * 3600 * 1000
        && proc.start (juce::StringArray { mine.getFullPathName(), "-U" }))
    {
        proc.waitForProcessToFinish (60000);
        settings().setValue ("ytdlpChecked", juce::String (now)); settings().saveIfNeeded();
    }
    return mine.existsAsFile() ? mine : bundled;
}

static std::vector<float> wavePeaks (const juce::File& f, int n, double& seconds, double& rate)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    std::vector<float> peaks;
    if (r == nullptr || r->lengthInSamples <= 0) return peaks;
    seconds = (double) r->lengthInSamples / r->sampleRate;
    rate = r->sampleRate;
    n = (int) juce::jmin ((juce::int64) n, (juce::int64) r->lengthInSamples);
    const auto step = r->lengthInSamples / n;
    float top = 1e-6f;
    for (int i = 0; i < n; ++i)
    {
        juce::Range<float> lv[2];
        r->readMaxLevels (i * step, step, lv, (int) juce::jmin (2u, r->numChannels));
        peaks.push_back (juce::jmax (std::abs (lv[0].getStart()), lv[0].getEnd()));
        top = juce::jmax (top, peaks.back());
    }
    for (auto& p : peaks) p /= top;
    return peaks;
}

static juce::String cleanTitle (const juce::String& raw)
{
    std::string t = raw.toStdString();
    const char* swaps[][2] = { { "\xef\xbc\x82", "\"" }, { "\xef\xbd\x9c", "|" }, { "\xe2\xa7\xb8", "/" }, { "\xef\xbc\x9a", ":" },
                               { "\xef\xbc\x9f", "?" }, { "\xef\xbc\x8a", "*" }, { "\xef\xbc\x9c", "<" }, { "\xef\xbc\x9e", ">" } };
    for (auto& s : swaps)
        for (size_t p; (p = t.find (s[0])) != std::string::npos;) t.replace (p, std::strlen (s[0]), s[1]);
    static const std::regex tag (R"(^\s*[\[\(\*]?\s*free(\s+for\s+profit)?\b\s*[\]\)\*]?\s*[-|:]?\s*)", std::regex::icase);
    auto out = juce::String::fromUTF8 (std::regex_replace (t, tag, "").c_str()).trim();
    return out.isEmpty() ? raw : out;
}

static juce::String trackTitle (const juce::File& f)
{
    static const std::regex videoId (R"( \[[\w-]{11}\]$)");
    const auto name = f.getFileNameWithoutExtension();
    return cleanTitle (juce::String::fromUTF8 (std::regex_replace (name.toStdString(), videoId, "").c_str()));
}

class BleedProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Thread
{
public:
    BleedProcessor()
        : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                           .withOutput ("Out", juce::AudioChannelSet::stereo())),
          Thread ("bleed2vst download") {}

    ~BleedProcessor() override
    {
        signalThreadShouldExit();
        for (int i = 0; i < 100 && isThreadRunning(); ++i) { proc.kill(); juce::Thread::sleep (50); }
        stopThread (1000);
    }

    struct State
    {
        juce::String status = "waiting for a link", title;
        juce::File file;
        Analysis result;
        bool busy = false;
        std::vector<float> peaks;
        double seconds = 0, rate = 0;
    };
    State getState() { const juce::ScopedLock sl (lock); return state; }

    bool isMp3() const { return mp3; }
    void setMp3 (bool on) { mp3 = on; settings().setValue ("mp3", on); settings().saveIfNeeded(); }

    void fetch (const juce::String& u)
    {
        if (isThreadRunning() || u.isEmpty()) return;
        url = u; local = juce::File();
        format = mp3 ? "mp3" : "wav";
        set ([] (State& s) { s.busy = true; s.status = "downloading..."; });
        startThread();
    }

    void analyse (const juce::File& f)
    {
        if (isThreadRunning() || ! f.existsAsFile()) return;
        local = f;
        set ([] (State& s) { s.busy = true; s.status = "analysing..."; });
        startThread();
    }

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainInputChannelSet() == l.getMainOutputChannelSet(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "bleed2vst"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

private:
    template <typename Fn> void set (Fn&& fn)
    {
        { const juce::ScopedLock sl (lock); fn (state); }
        sendChangeMessage();
    }

    void run() override
    {
        if (local.existsAsFile()) return finish (local);
        auto dir = sampleDir();
        dir.createDirectory();
        const auto exe = ytdlp (proc);
        if (threadShouldExit()) return;
        juce::StringArray args { exe.getFullPathName(), "--encoding", "utf-8", "--no-playlist", "--no-progress", "--no-warnings",
                                 "-f", "bestaudio/best", "-x", "--audio-format", format, "--audio-quality", "0",
                                 "-o", dir.getFullPathName() + "\\%(title)s [%(id)s].%(ext)s",
                                 "--print", "after_move:filepath", url };

        if (auto ff = analysis::findTool ("ffmpeg.exe"); ff.existsAsFile()) { args.insert (1, ff.getFullPathName()); args.insert (1, "--ffmpeg-location"); }
        if (auto node = analysis::findTool ("node.exe"); node.existsAsFile()) { args.insert (1, "node:" + node.getFullPathName()); args.insert (1, "--js-runtimes"); }
        if (! exe.existsAsFile())
            return set ([] (State& s) { s.busy = false; s.status = "error: yt-dlp is missing, reinstall bleed2vst"; });

        auto fast = args;
        fast.insert (1, "youtube:player_client=default,-tv_samsung");
        fast.insert (1, "--extractor-args");
        juce::StringArray lines;
        juce::File file;
        for (auto* attempt : { &fast, &args })
        {
            if (! proc.start (*attempt))
                return set ([] (State& s) { s.busy = false; s.status = "error: yt-dlp is missing, reinstall bleed2vst"; });
            auto out = juce::String::fromUTF8 (proc.readAllProcessOutput().toRawUTF8());
            if (threadShouldExit()) return;
            lines = juce::StringArray::fromLines (out.trim());
            file = juce::File (lines[lines.size() - 1].trim());
            if (proc.getExitCode() == 0 && file.existsAsFile()) break;
        }
        if (proc.getExitCode() != 0 || ! file.existsAsFile())
        {
            auto err = lines.size() ? lines[lines.size() - 1] : juce::String ("download failed");
            for (auto& l : lines) if (l.contains ("ERROR")) err = l;
            return set ([err] (State& s) { s.busy = false; s.status = "error: " + err.substring (0, 160); });
        }
        finish (file);
    }

    void finish (const juce::File& file)
    {
        set ([] (State& s) { s.status = "analysing..."; });
        Analysis a;
        const auto engineErr = analysis::analyseWithEngine (file, a, proc);
        const bool engine = engineErr.isEmpty();
        if (! engine)
            juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("bleed2vst-log.txt").appendText (juce::Time::getCurrentTime().toString (true, true) + "  " + engineErr + "\n");
        if (threadShouldExit()) return;
        const bool ok = engine || analysis::analyseFile (file, a);

        auto title = trackTitle (file);
        double seconds = 0, rate = 0;
        auto peaks = wavePeaks (file, 160, seconds, rate);
        set ([=] (State& s)
        {
            s.busy = false; s.file = file; s.title = title; s.result = a; s.peaks = peaks; s.seconds = seconds; s.rate = rate;
            s.status = ! ok ? "couldn't read the audio"
                     : engine ? "ready"
                              : "ready (basic analysis - " + engineErr + ")";
        });
    }

    juce::CriticalSection lock;
    State state;
    juce::String url, format = "wav";
    juce::File local;
    std::atomic<bool> mp3 { settings().getBoolValue ("mp3", false) };
    juce::ChildProcess proc;
};

#ifndef B2V_SANS
#define B2V_SANS "Segoe UI"
#endif
#ifndef B2V_MONO
#define B2V_MONO "Consolas"
#endif

namespace ui
{
// Strictly black and white. Greys only for secondary text and hairlines.
static const juce::Colour bg (0xff000000), fg (0xffffffff), dim (0xff8c8c8c), line (0xff3a3a3a), lineHi (0xffffffff),
                          panel (0xff0c0c0c);
static constexpr int pad = 24;

static juce::Font font (float h, const char* style = "Regular", const char* family = B2V_SANS)
{
    auto o = juce::FontOptions().withName (family).withStyle (style);
    return juce::Font (h >= 20 ? o.withHeight (h) : o.withPointHeight (h));
}
static juce::Font label (float h = 10.5f) { return font (h, "Semibold").withExtraKerningFactor (0.14f); }
static juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
static float width (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

static void box (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour edge = line)
{
    g.setColour (panel); g.fillRect (r);
    g.setColour (edge);  g.drawRect (r, 1.0f);
}

static void folderIcon (juce::Graphics& g, juce::Rectangle<float> c)
{
    auto f = c.withSizeKeepingCentre (12, 9.5f);
    juce::Path p;
    p.startNewSubPath (f.getX(), f.getBottom());
    p.lineTo (f.getX(), f.getY());
    p.lineTo (f.getX() + 5, f.getY());
    p.lineTo (f.getX() + 6.5f, f.getY() + 2);
    p.lineTo (f.getRight(), f.getY() + 2);
    p.lineTo (f.getRight(), f.getBottom());
    p.closeSubPath();
    g.strokePath (p, juce::PathStrokeType (1.3f));
}

static void drop (juce::Graphics& g, juce::Point<float> c, float h)
{
    juce::Path p;
    p.startNewSubPath (c.x, c.y - h * 0.5f);
    p.cubicTo (c.x + h * 0.04f, c.y - h * 0.2f, c.x + h * 0.32f, c.y - h * 0.02f, c.x + h * 0.32f, c.y + h * 0.17f);
    p.cubicTo (c.x + h * 0.32f, c.y + h * 0.38f, c.x + h * 0.18f, c.y + h * 0.5f, c.x, c.y + h * 0.5f);
    p.cubicTo (c.x - h * 0.18f, c.y + h * 0.5f, c.x - h * 0.32f, c.y + h * 0.38f, c.x - h * 0.32f, c.y + h * 0.17f);
    p.cubicTo (c.x - h * 0.32f, c.y - h * 0.02f, c.x - h * 0.04f, c.y - h * 0.2f, c.x, c.y - h * 0.5f);
    p.closeSubPath();
    g.fillPath (p);
}

struct LookAndFeel : juce::LookAndFeel_V4
{
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat();
        if (b.getComponentID() == "fmt")
        {
            if (b.getToggleState()) { g.setColour (fg); g.fillRect (r); }
            return;
        }
        g.setColour (panel); g.fillRect (r);
        g.setColour (over || down ? lineHi : line); g.drawRect (r, 1.0f);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool) override
    {
        if (b.getComponentID() == "fmt")
        {
            const auto c = b.getToggleState() ? bg : over ? fg : dim;
            g.setColour (b.isEnabled() ? c : c.withAlpha (0.5f)); g.setFont (label (11));
            g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
            return;
        }
        g.setColour (over ? fg : dim);
        folderIcon (g, b.getLocalBounds().toFloat());
    }
};
}

class WaveStrip : public juce::Component
{
public:
    juce::File file;
    std::vector<float> peaks;
    double seconds = 0;
    bool busy = false;
    float phase = 0;

    void paint (juce::Graphics& g) override
    {
        using namespace ui;
        auto r = getLocalBounds().toFloat();
        const bool ready = file.existsAsFile() && ! peaks.empty(), over = ready && isMouseOver();
        box (g, r, over ? lineHi : line);

        auto in = r.reduced (16, 14);
        auto foot = in.removeFromBottom (26);
        in.removeFromBottom (8);
        if (! ready && ! busy)
        {
            g.setColour (dim); g.setFont (label (10.5f));
            g.drawText ("YOUR SAMPLE SHOWS UP HERE", r, juce::Justification::centred);
            return;
        }
        const int bars = 80;
        const float bw = in.getWidth() / bars;
        for (int i = 0; i < bars; ++i)
        {
            const float s = std::sin (i * 0.3f - phase);
            const float v = juce::jmax (0.06f, ready ? peaks[(size_t) (i * (int) peaks.size() / bars)] : 0.3f + 0.15f * s);
            const float h = v * in.getHeight();
            g.setColour (ready ? fg.withAlpha (over ? 1.0f : 0.78f) : fg.withAlpha (0.18f + 0.25f * (0.5f + 0.5f * s)));
            g.fillRect (in.getX() + i * bw + bw * 0.2f, in.getCentreY() - h / 2, bw * 0.6f, h);
        }

        g.setColour (dim); g.setFont (font (12, "Regular", B2V_MONO));
        if (ready)
        {
            g.drawText ("0:00", foot, juce::Justification::centredLeft);
            g.drawText (juce::String ((int) seconds / 60) + ":" + juce::String ((int) seconds % 60).paddedLeft ('0', 2), foot, juce::Justification::centredRight);
        }

        const juce::String text = ready ? "DRAG INTO FL STUDIO" : "WORKING...";
        const float pw = width (label (11), text) + 32;
        auto p = foot.withSizeKeepingCentre (pw, 24);
        if (ready) { g.setColour (fg); g.fillRect (p); }
        else       { g.setColour (line); g.drawRect (p, 1.0f); }
        g.setColour (ready ? bg : dim); g.setFont (label (11));
        g.drawText (text, p, juce::Justification::centred);
    }
    void mouseEnter (const juce::MouseEvent&) override { setMouseCursor (file.existsAsFile() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent&) override
    {
        if (file.existsAsFile() && ! dragging)
        {
            dragging = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                       [this] { dragging = false; });
        }
    }
private:
    bool dragging = false;
};

class BleedEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::ChangeListener, private juce::Timer
{
public:
    explicit BleedEditor (BleedProcessor& p) : AudioProcessorEditor (p), proc (p)
    {
        using namespace ui;
        setLookAndFeel (&lnf);
        url.setTextToShowWhenEmpty ("Paste a YouTube link or drop a file", dim);
        url.setFont (font (14));
        url.setIndents (0, 0);
        url.setJustification (juce::Justification::centredLeft);
        for (auto id : { juce::TextEditor::backgroundColourId, juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId })
            url.setColour (id, juce::Colours::transparentBlack);
        url.setColour (juce::TextEditor::textColourId, fg);
        url.setColour (juce::TextEditor::highlightColourId, fg);
        url.setColour (juce::TextEditor::highlightedTextColourId, bg);
        url.setColour (juce::CaretComponent::caretColourId, fg);
        url.onReturnKey = [this] { proc.fetch (url.getText().trim()); };
        url.onFocusLost = [this] { repaint(); };
        url.onTextChange = [this]
        {
            static const std::regex link (R"((youtube\.com/(watch\?.*v=|shorts/|live/)|youtu\.be/)[\w-]{11})", std::regex::icase);
            const auto t = url.getText().trim();
            if (t != lastAuto && std::regex_search (t.toStdString(), link)) { lastAuto = t; proc.fetch (t); url.setCaretPosition (0); }
            repaint();
        };

        for (auto* b : { &wavBtn, &mp3Btn })
        {
            b->setComponentID ("fmt");
            b->setClickingTogglesState (true);
            b->setRadioGroupId (2);
            b->onClick = [this] { proc.setMp3 (mp3Btn.getToggleState()); };
        }
        (proc.isMp3() ? mp3Btn : wavBtn).setToggleState (true, juce::dontSendNotification);

        folder.onClick = [] { sampleDir().createDirectory(); sampleDir().startAsProcess(); };
        folder.setTitle ("Open sample folder");

        for (auto* c : std::initializer_list<juce::Component*> { &url, &wavBtn, &mp3Btn, &folder, &wave })
            addAndMakeVisible (c);
        proc.addChangeListener (this);
        setSize (480, 436);
        refresh();
    }
    ~BleedEditor() override { proc.removeChangeListener (this); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        using namespace ui;
        auto st = proc.getState();
        const auto& a = st.result;
        const bool has = a.bpm > 0, err = st.status.startsWith ("error");
        const float W = (float) getWidth();
        const auto dot = utf8 (" \xc2\xb7 ");
        g.fillAll (bg);

        // header: drop mark, wordmark, status
        g.setColour (fg);
        drop (g, { (float) pad + 6, 32 }, 22);
        g.setFont (font (20, "Semibold").withExtraKerningFactor (0.02f));
        g.drawText ("bleed2vst", pad + 22, 18, 200, 28, juce::Justification::centredLeft);

        const juce::String word = err ? "ERROR" : st.busy ? (st.status.startsWith ("analys") ? "ANALYSING" : "DOWNLOADING") : has ? "READY" : "IDLE";
        const float pw = width (label (10.5f), word) + (err ? 20.0f : 24.0f);
        juce::Rectangle<float> status ((float) folder.getX() - 14 - pw, 24, pw, 20);
        if (err)
        {
            g.setColour (fg); g.fillRect (status);
            g.setColour (bg); g.setFont (label (10.5f));
            g.drawText (word, status, juce::Justification::centred);
        }
        else
        {
            const float pulse = st.busy ? 0.35f + 0.65f * (0.5f + 0.5f * std::sin (wave.phase * 0.6f)) : 1.0f;
            const juce::Rectangle<float> d (status.getX(), status.getCentreY() - 3.5f, 7, 7);
            g.setColour (has || st.busy ? fg.withAlpha (pulse) : dim);
            if (has || st.busy) g.fillEllipse (d); else g.drawEllipse (d.reduced (0.5f), 1.0f);
            g.setColour (has || st.busy ? fg : dim); g.setFont (label (10.5f));
            g.drawText (word, status.withTrimmedLeft (15), juce::Justification::centredLeft);
        }

        // link input
        auto in = inputBox.toFloat();
        box (g, in, url.hasKeyboardFocus (true) ? lineHi : line);
        box (g, fmtBox.toFloat());
        const juce::Point<float> ic (in.getX() + 24, in.getCentreY());
        if (st.busy)
        {
            juce::Path arc; arc.addCentredArc (ic.x, ic.y, 7, 7, wave.phase, 0, juce::MathConstants<float>::pi * 1.4f, true);
            g.setColour (fg);
            g.strokePath (arc, juce::PathStrokeType (1.8f));
        }
        else
        {
            juce::Path play;
            play.addTriangle (ic.x - 4, ic.y - 6, ic.x - 4, ic.y + 6, ic.x + 6, ic.y);
            g.setColour (url.getText().isNotEmpty() ? fg : dim);
            g.strokePath (play, juce::PathStrokeType (1.4f, juce::PathStrokeType::mitered));
        }
        if (has && ! st.busy && ! err && url.getText().isNotEmpty())
        {
            const juce::Point<float> ck (in.getRight() - 24, in.getCentreY());
            g.setColour (fg); g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre (ck));
            juce::Path tick; tick.startNewSubPath (ck.x - 3.8f, ck.y + 0.2f); tick.lineTo (ck.x - 1.2f, ck.y + 2.8f); tick.lineTo (ck.x + 3.8f, ck.y - 2.6f);
            g.setColour (bg);
            g.strokePath (tick, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // track line
        const int tx = pad, tw = (int) W - 2 * pad;
        g.setColour (st.title.isEmpty() ? dim : fg); g.setFont (font (14.5f, "Semibold"));
        g.drawText (st.title.isEmpty() ? juce::String ("No track yet") : st.title, tx, 130, tw, 20, juce::Justification::centredLeft, true);
        juce::String meta;
        if (err)          meta = st.status.fromFirstOccurrenceOf ("error: ", false, false);
        else if (st.busy) meta = st.status.startsWith ("analys") ? "Detecting tempo and key..." : "Grabbing the audio as " + juce::String (proc.isMp3() ? "mp3" : "wav") + "...";
        else if (st.seconds > 0)
            meta = juce::String ((int) st.seconds / 60) + ":" + juce::String ((int) st.seconds % 60).paddedLeft ('0', 2) + dot + st.file.getFileExtension().substring (1).toLowerCase()
                 + (st.rate > 0 ? dot + juce::String (st.rate / 1000.0, 1) + " kHz" : "")
                 + (st.status.contains ("basic") ? dot + "basic: " + st.status.fromFirstOccurrenceOf (" - ", false, false).dropLastCharacters (1) : "");
        else              meta = "Tempo and key show up after the download";
        g.setColour (dim); g.setFont (font (12, "Regular", B2V_MONO));
        g.drawText (meta, tx, 152, tw, 17, juce::Justification::centredLeft, true);

        // tempo + key
        juce::Rectangle<float> cards ((float) pad, 196, W - 2 * pad, 104);
        auto left = cards.removeFromLeft ((cards.getWidth() - 16) / 2);
        cards.removeFromLeft (16);
        auto card = [&] (juce::Rectangle<float> r, const char* name, const juce::String& value, const juce::String& unit, const juce::String& note)
        {
            box (g, r);
            r.reduce (16, 13);
            g.setColour (dim); g.setFont (label());
            g.drawText (name, r.removeFromTop (14), juce::Justification::centredLeft);
            const bool bpm = unit == "bpm";
            const auto bf = font (46), uf = bpm ? label (11) : font (22);
            const juce::Rectangle<int> vb ((int) r.getX(), (int) r.getY() + 2, (int) r.getWidth(), 54);
            g.setColour (has ? fg : line); g.setFont (bf);
            g.drawText (value, vb, juce::Justification::centredLeft, false);
            if (has)
            {
                g.setColour (bpm ? dim : fg); g.setFont (uf);
                const int ux = (int) (r.getX() + width (bf, value) + (bpm ? 8 : 4));
                g.drawText (bpm ? juce::String ("BPM") : unit, juce::Rectangle<int> (ux, vb.getY(), 90, vb.getHeight() - 9),
                            juce::Justification::bottomLeft, false);
            }
            g.setColour (dim); g.setFont (font (12, "Regular", B2V_MONO));
            g.drawText (note, r.withTop (r.getBottom() - 16), juce::Justification::centredLeft, true);
        };

        const auto none = juce::String::charToString (0x2014);
        card (left, "TEMPO", has ? juce::String (juce::roundToInt (a.bpm)) : none, "bpm",
              has ? juce::String (a.bpm, 2) + " exact" : "");

        juce::String aka;
        if (has && a.key[1] == '#')
        {
            const juce::String sharp[] = { "C#", "D#", "F#", "G#", "A#" }, flat[] = { "Db", "Eb", "Gb", "Ab", "Bb" };
            for (int i = 0; i < 5; ++i)
                if (a.key.startsWith (sharp[i])) aka = dot + "aka " + flat[i] + a.key.substring (2);
        }
        const auto tonic = a.key.upToFirstOccurrenceOf (" ", false, false);
        card (cards, "KEY", has ? tonic : none, has ? a.key.substring (tonic.length()) : "",
              has ? "rel " + a.relative + aka : "");
        if (has)
        {
            const float cw = width (label (11), a.camelot) + 16;
            const juce::Rectangle<float> badge (cards.getRight() - 14 - cw, cards.getY() + 11, cw, 20);
            g.setColour (fg); g.fillRect (badge);
            g.setColour (bg); g.setFont (label (11));
            g.drawText (a.camelot, badge, juce::Justification::centred);
        }
    }

    void resized() override
    {
        const int W = getWidth();
        folder.setBounds (W - ui::pad - 28, 22, 28, 24);
        fmtBox = { W - ui::pad - 104, 66, 104, 44 };
        inputBox = { ui::pad, 66, fmtBox.getX() - 16 - ui::pad, 44 };
        auto seg = fmtBox.reduced (5);
        wavBtn.setBounds (seg.removeFromLeft (seg.getWidth() / 2));
        mp3Btn.setBounds (seg);
        url.setBounds (inputBox.reduced (0, 6).withTrimmedLeft (44).withTrimmedRight (40));
        wave.setBounds (ui::pad, 318, W - 2 * ui::pad, 96);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        const juce::File f (files[0]);
        const auto st = proc.getState();
        return files.size() == 1 && ! st.busy && f.hasFileExtension ("wav;mp3;flac;ogg;aif;aiff") && f != st.file;
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { setDropping (true); }
    void fileDragExit (const juce::StringArray&) override { setDropping (false); }
    void filesDropped (const juce::StringArray& files, int, int) override { setDropping (false); url.clear(); proc.analyse (juce::File (files[0])); }
    void setDropping (bool on) { dropping = on; repaint(); }

    void paintOverChildren (juce::Graphics& g) override
    {
        using namespace ui;
        if (! dropping) return;
        g.fillAll (bg.withAlpha (0.96f));
        auto r = getLocalBounds().toFloat().reduced (18);
        juce::Path edge, dashed; edge.addRectangle (r);
        const float dash[] = { 10, 8 };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, edge, dash, 2);
        g.setColour (fg); g.fillPath (dashed);

        const auto c = r.getCentre().translated (0, -44);
        juce::Path arrow;
        arrow.startNewSubPath (c.x, c.y - 24); arrow.lineTo (c.x, c.y + 8);
        arrow.startNewSubPath (c.x - 12, c.y - 4); arrow.lineTo (c.x, c.y + 9); arrow.lineTo (c.x + 12, c.y - 4);
        arrow.startNewSubPath (c.x - 22, c.y + 12); arrow.lineTo (c.x - 22, c.y + 24); arrow.lineTo (c.x + 22, c.y + 24); arrow.lineTo (c.x + 22, c.y + 12);
        g.strokePath (arrow, juce::PathStrokeType (2.0f));

        auto words = juce::Rectangle<float> (r.getX(), c.y + 44, r.getWidth(), 40);
        g.setFont (font (32, "Regular").withExtraKerningFactor (0.08f));
        g.drawText ("DROP FILE", words, juce::Justification::centred);
        g.setColour (dim); g.setFont (label (11));
        g.drawText ("GET THE BPM + KEY", words.translated (0, 40).withHeight (20), juce::Justification::centred);
    }

    void timerCallback() override
    {
        wave.phase += 0.18f;
        wave.repaint();
        repaint (inputBox.withWidth (48));
        repaint (0, 14, getWidth(), 40);
    }
    void refresh()
    {
        auto st = proc.getState();
        wave.file = st.file;
        wave.peaks = st.peaks;
        wave.seconds = st.seconds;
        wave.busy = st.busy;
        wave.repaint();
        url.setEnabled (! st.busy);
        wavBtn.setEnabled (! st.busy); mp3Btn.setEnabled (! st.busy);
        if (st.busy) startTimerHz (30); else stopTimer();
        if (wasBusy && ! st.busy && st.file.existsAsFile()) { url.setText ({}, false); lastAuto = {}; }
        wasBusy = st.busy;
        repaint();
    }

    ui::LookAndFeel lnf;
    BleedProcessor& proc;
    juce::Rectangle<int> inputBox, fmtBox;
    juce::TextEditor url;
    bool wasBusy = false, dropping = false;
    juce::String lastAuto;
    juce::TextButton folder, wavBtn { "WAV" }, mp3Btn { "MP3" };
    WaveStrip wave;
};

juce::AudioProcessorEditor* BleedProcessor::createEditor() { return new BleedEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BleedProcessor(); }
