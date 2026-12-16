#pragma once

struct Canvas {
    juce::Graphics* g = nullptr;
    juce::Path path;

    void startFrame() { path.clear(); }
    void endFrame() {}
    void clipGraph() { g->saveState(); g->reduceClipRegion(52, 77, 912, 288); }
    void unclip() { g->restoreState(); }
    void color(U rgb, double alpha = 1.) {
        g->setColour(juce::Colour(0xff000000u | rgb).withAlpha(float(alpha)));
    }
    void box(double x, double y, double w, double h, U c, double a = 1.) {
        color(c, a);
        g->fillRect(float(min(x, x + w)), float(y), float(abs(w)), float(h));
    }
    void line(double x, double y, double u, double v, U c, double thickness = 1.) {
        color(c);
        g->drawLine(float(x), float(y), float(u), float(v), float(thickness));
    }
    void label(double x, double y, ID t, U c = 0xe6edf4, double size = 12,
               bool centre = true, bool bold = false) {
        color(c);
        g->setFont(juce::Font(juce::FontOptions(float(size * 1.2),
                    bold ? juce::Font::bold : juce::Font::plain)));
        g->drawSingleLineText(t, int(round(x)), int(round(y)),
                              centre ? juce::Justification::horizontallyCentred : juce::Justification::left);
    }
    void pathStart(double x, double y) { path.startNewSubPath(float(x), float(y)); }
    void pathLine(double x, double y) { path.lineTo(float(x), float(y)); }
    void arcPath(double x, double y, double r, double a, double b) {
        // JUCE measures clockwise angles from the top of the circle.
        path.addCentredArc(float(x), float(y), float(r), float(r), 0,
                           float(a + pi/2), float(b + pi/2), true);
    }
    void fillPath() { g->fillPath(path); path.clear(); }
    void strokePath(double width) {
        g->strokePath(path, juce::PathStrokeType(float(width)));
        path.clear();
    }
};
