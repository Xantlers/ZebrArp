// Plays the scenes that parity.cjs writes, and prints the sound as raw 64-bit samples, left and right in turn.
#include "../src/Settings.h"
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>
int main()
{
  zebra::Synth s; s.fixed = true; double rate; std::cin >> rate; s.reset(rate);
  std::string op; std::vector<double> v(zebra::kCount), l, r;
  while (std::cin >> op)
  {
    if (op == "panel") { for (auto& x : v) std::cin >> x; s.setPanel(zebra::panelFrom([&](zebra::Id i) { return v[i]; })); }
    int n; if (op == "on") { std::cin >> n; s.noteOn(n, zebra::Synth::kScreen); }
    if (op == "off") { std::cin >> n; s.noteOff(n, zebra::Synth::kScreen); }
    // Odd block sizes on purpose: a DAW can ask for any number of samples.
    if (op == "run") { std::cin >> n; for (int size = 1; n > 0; size = size % 97 + 13) { const int k = std::min(n, size); l.resize(k); r.resize(k); s.process(l.data(), r.data(), k); for (int i = 0; i < k; i++) { fwrite(&l[i], 8, 1, stdout); fwrite(&r[i], 8, 1, stdout); } n -= k; } }
  }
}
