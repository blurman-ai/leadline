// Fixed GR4 bend, measured on exported linework. Equal-arm turning angles
// follow the arc-length idea of Arkin et al. (1991), DOI 10.1109/34.75509.
#include <algorithm>
#include <cmath>
#include <complex>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <vector>

using Point = std::complex<double>;
using Key = std::pair<std::string, std::string>;
using Graph = std::map<Key, std::vector<Key>>;
using Arc = std::map<double, Point>;
using Lines = std::vector<Arc>;

Graph readEdges(const std::string &file, const std::string &type)
{
  Graph g;
  std::ifstream in(file);
  std::string line, kind, name;
  Key a, b;
  while (std::getline(in, line))
  {
    std::istringstream row(line);
    if (!(row >> kind >> name) || kind != "PLAN" || name != type)
      continue;
    if (!(row >> a.first >> a.second >> b.first >> b.second) || a == b)
      throw std::runtime_error("invalid segment");
    g[a].push_back(b);
    g[b].push_back(a);
  }
  if (g.empty())
    throw std::runtime_error(file);
  return g;
}

Lines chains(Graph g)
{
  Lines lines;
  while (!g.empty())
  {
    auto start = std::find_if(g.begin(), g.end(), [](auto &p) { return p.second.size() == 1; });
    if (start == g.end())
      start = g.begin();
    Key k = start->first, prev;
    Arc a;
    while (true)
    {
      Point p{std::stod(k.first), std::stod(k.second)};
      double s = a.empty() ? 0 : a.rbegin()->first + std::abs(p - a.rbegin()->second);
      a.emplace(s, p);
      if (!g.count(k))
        break;
      auto adj = g.at(k);
      if (adj.size() > 2)
        throw std::runtime_error("branch in crop");
      g.erase(k);
      if (adj.size() == 1 && adj.front() == prev)
        break;
      auto next = adj[0] == prev ? adj.at(1) : adj[0];
      prev = k;
      k = next;
    }
    lines.push_back(a);
  }
  return lines;
}

Point at(const Arc &a, double s)
{
  auto b = a.lower_bound(s);
  if (b == a.end())
    throw std::runtime_error("outside curve");
  if (b->first == s)
    return b->second;
  auto c = std::prev(b);
  return c->second + (b->second - c->second) * ((s - c->first) / (b->first - c->first));
}

struct Projection
{
  const Arc *arc = nullptr;
  double s = 0, distance = INFINITY;
};

Projection project(Point p, const Lines &lines)
{
  Projection best;
  for (const auto &a : lines)
    for (auto i = std::next(a.begin()); i != a.end(); ++i)
    {
      Point u = std::prev(i)->second, v = i->second - u;
      const double t = std::clamp(std::real((p - u) / v), 0., 1.);
      const double d = std::abs(p - u - v * t);
      if (d < best.distance)
        best = {&a, t == 1 ? i->first : std::prev(i)->first + t * (i->first - std::prev(i)->first), d};
    }
  if (!best.arc)
    throw std::runtime_error("no projection");
  return best;
}

struct Measure
{
  double turn = 0, error = 0, arm = 0;
  Point worst;
  int count = 0;
};

bool inBend(Point p) { return p.real() >= 29750 && p.real() <= 30400 && p.imag() >= 37150 && p.imag() <= 37700; }

double signedTurn(const Arc &arc, double s, double arm)
{
  Point p = at(arc, s);
  if (arc.begin()->second == arc.rbegin()->second)
    throw std::runtime_error("closed branch in evaluated bend");
  if (s < arm || s + arm > arc.rbegin()->first)
    throw std::runtime_error("incomplete bend");
  Point u = p - at(arc, s - arm), v = at(arc, s + arm) - p;
  if (!std::abs(u) || !std::abs(v))
    throw std::runtime_error("return");
  return std::arg(v / u) * 180 / std::acos(-1.);
}

void observe(const Arc &arc, double s, const Lines &target, Measure &m)
{
  Point p = at(arc, s);
  if (!inBend(p))
    return;
  double turn = std::abs(signedTurn(arc, s, m.arm));
  if (turn > m.turn)
  {
    m.turn = turn;
    m.worst = p;
  }
  m.error = std::max(m.error, project(p, target).distance);
  ++m.count;
}

void compareAt(const Arc &a, double s, const Lines &source, const Lines &target)
{
  Point p = at(a, s);
  if (!inBend(p))
    return;
  auto q = project(p, target);
  const Arc &b = *q.arc;
  auto r = project(at(b, q.s), source);
  constexpr double arm = 100;
  if (q.s < arm || q.s + arm > b.rbegin()->first || s < arm || s + arm > a.rbegin()->first)
    throw std::runtime_error("cropped correspondence");
  const auto axis = at(a, s + arm) - at(a, s - arm), other = at(b, q.s + arm) - at(b, q.s - arm);
  const double alignment = std::real(other / axis);
  if (!std::isfinite(alignment) || alignment == 0)
    throw std::runtime_error("ambiguous orientation");
  const int sign = alignment > 0 ? 1 : -1;
  for (int h : {10, 25, 50, 100})
  {
    double x = signedTurn(a, s, h), y = sign * signedTurn(b, q.s, h);
    std::cout << s << " " << p.real() << " " << p.imag() << " " << q.s << " " << q.distance << " " << (&a == r.arc)
              << " " << std::abs(r.s - s) << " " << h << " " << x << " " << y << " "
              << std::abs(std::remainder(x - y, 360.));
    for (auto pt : {at(a, s - h), at(a, s + h), at(b, q.s), at(b, q.s - sign * h), at(b, q.s + sign * h)})
      std::cout << " " << pt.real() << " " << pt.imag();
    std::cout << '\n';
  }
}

Measure measure(const Lines &source, const Lines &target, double arm)
{
  Measure m;
  m.arm = arm;
  for (const auto &arc : source)
  {
    for (auto &item : arc)
      observe(arc, item.first, target, m);
    for (double s = 0; s < arc.rbegin()->first; s += 1.)
      observe(arc, s, target, m);
  }
  if (!m.count)
    throw std::runtime_error("empty bend");
  return m;
}

#include "fixed.h"

int main(int argc, char **argv)
try
{
  if (argc == 2 && std::string(argv[1]) == "--audit")
  {
    auditCandidates();
    return 0;
  }
  if (argc == 2 && std::string(argv[1]) == "--trace")
  {
    auditCandidates(true);
    return 0;
  }
  if (argc < 2)
    throw std::runtime_error("provide a holdout plot");
  if (argc >= 3 && std::string(argv[1]) == "--draw")
  {
    std::cout.precision(11);
    for (int i = 2; i < argc; ++i)
      frozenSites(argv[i], true);
    return 0;
  }
  if (argc >= 3 && std::string(argv[1]) == "--fixed")
  {
    std::cout.precision(10);
    std::cout << "plot site refSpan recSpan pairedMax x y d10 d25 d50 d100\n";
    for (int i = 2; i < argc; ++i)
      frozenSites(argv[i], false);
    return 0;
  }
  if (argc == 3 && std::string(argv[1]) == "--pairs")
  {
    const auto ref = chains(readEdges(argv[2], "REF")), rec = chains(readEdges(argv[2], "RECON"));
    std::cout.precision(11);
    std::cout << "s x y projected distance sameChain returnDrift arm refTurn orientedTurn delta ax ay bx by qx qy cx "
                 "cy dx dy\n";
    for (const auto &a : ref)
      for (double s = 0; s < a.rbegin()->first; s += 1.)
        compareAt(a, s, ref, rec);
    return 0;
  }
  std::cout << "plot arm refN refTurn reconTurn refToRecon reconToRef worstX worstY components\n";
  for (int i = 1; i < argc; ++i)
  {
    const auto ref = chains(readEdges(argv[i], "REF"));
    const auto rec = chains(readEdges(argv[i], "RECON"));
    for (int arm : {10, 25, 50, 100})
    {
      const auto a = measure(ref, rec, arm), b = measure(rec, ref, arm);
      std::cout << argv[i] << " " << arm << " " << a.count << " " << a.turn << " " << b.turn << " " << a.error << " "
                << b.error << " " << b.worst.real() << " " << b.worst.imag() << " " << rec.size() << std::endl;
    }
  }
}
catch (const std::exception &e)
{
  std::cerr << e.what() << '\n';
  return 1;
}
