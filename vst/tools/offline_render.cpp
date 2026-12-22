// S-011 offline renderer: renders a stream of cents from a text file with SynthVoice (exact render.py envelope).
#include "SynthVoice.h"
#include <cstdio>
#include <fstream>
#include <vector>
#include <string>
int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: soc_offline_render <notes.txt> <out.wav>\n"); return 2; }
    std::ifstream in(argv[1]);
    std::vector<double> notes; double c;
    while (in >> c) notes.push_back(c);
    auto y = soc::SynthVoice::renderOffline(notes, 44100.0, 0.5, 4, 220.0);
    return soc::SynthVoice::writeWav16(argv[2], y, 44100) ? 0 : 1;
}
