#include "engine.hpp"
#include <iostream>

int main() {
    Engine engine;
    auto set = [&](int id, double x) { engine.params[id] = spec(id).norm(x); };
    set(Freq, 1000);
    set(Threshold, -35);
    set(Source, 1);
    set(Range, -9);
    for (int sr : {44100, 48000, 96000}) {
        engine.rate = sr;
        for (int channels : {1, 2}) {
            for (int test = 0; test < 5; ++test) {
                set(Bypass, test == 2);
                set(Mix, test == 3 ? 0 : 100);
                set(Range, test == 4 ? 6 : -9);
                engine.reset();
                double before = 0, after = 0;
                constexpr int n = 127;
                float left[n], right[n], key[n];
                float* main[] = {left, right};
                float* aux[] = {key};
                for (int offset = 0; offset < sr; offset += n) {
                    for (int i = 0; i < n; ++i) {
                        key[i] = float(sin(2000 * pi * (i + offset) / sr));
                        left[i] = right[i] = key[i] * .25f;
                        if (offset > sr / 2) before += left[i] * left[i];
                    }
                    engine.render(main, main, test ? aux : nullptr, channels, test ? 1 : 0, n);
                    for (int i = 0; i < n; ++i) {
                        if (!isfinite(left[i]) || (channels == 2 && left[i] != right[i])) return 1;
                        if (offset > sr / 2) after += left[i] * left[i];
                    }
                }
                double expected = test == 1 ? -9 : test == 4 ? 6 : 0;
                if (abs(.5 * db(after / before) - expected) > .02) {
                    cerr << "Gain mismatch at " << sr << " Hz, " << channels
                         << " channels, case " << test << endl;
                    return 1;
                }
            }
        }
    }
    cout << "30 engine cases passed\n";
}
