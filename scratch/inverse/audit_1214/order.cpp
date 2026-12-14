// Metamorphic check on the actual scorer. Preserve the reference and every undirected edge.
#define main scorerMain
#include "../iso_quality.cpp"
#undef main
#include <iomanip>
#include <random>

int main(int argc, char **argv)
{
  std::cout << "file trial segments length max10 max3 spikes decision\n";
  for (int i = 1; i < argc; ++i)
  {
    std::vector<std::pair<std::string, std::vector<Segment>>> groups;
    if (!readPlot(argv[i], groups))
      return 1;
    std::vector<Segment> ref, rec;
    for (auto &g : groups)
      if (g.first == "REF")
        ref = g.second;
      else if (g.first == "RECON")
        rec = g.second;
    const auto target = analyze(ref);
    const auto original = filterByRefBbox(rec, ref, 500.0);
    if (ref.empty() || original.empty())
      return 2;
    for (unsigned seed = 0; seed <= 100; ++seed)
    {
      auto v = original;
      std::mt19937 rng(seed);
      if (seed)
        std::shuffle(v.begin(), v.end(), rng);
      const auto m = analyze(v);
      std::cout << baseName(argv[i]) << ' ' << seed << ' ' << v.size() << ' ' << std::setprecision(12) << m.totalLengthM
                << ' ' << m.maxTurn10 << ' ' << m.maxTurn3 << ' ' << m.spikes50 << ' '
                << (evaluateGate(target, m).fail ? "FAIL" : "PASS") << '\n';
    }
  }
}
