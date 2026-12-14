#pragma once
// One explicit monotone coupling of two open arcs. Fréchet upper bound,
// Alt & Godau (1995), not a search for the shortest leash.
#include <set>
struct Span
{
  Projection start, finish;
  double length() const { return std::abs(finish.s - start.s); }
  double s(double fraction) const { return fraction == 1 ? finish.s : start.s + fraction * (finish.s - start.s); }
  Point point(double fraction) const { return at(*start.arc, s(fraction)); }
  bool usable() const
  {
    return start.arc == finish.arc && start.s != finish.s && start.arc->begin()->second != start.arc->rbegin()->second;
  }
};

void breakpoints(const Span &line, std::set<double> &samples)
{
  for (auto &vertex : *line.start.arc)
  {
    double u = (vertex.first - line.start.s) / (line.finish.s - line.start.s);
    if (u > 0 && u < 1)
      samples.insert(u);
  }
}

void reportSpan(const std::string &label, const Span &a, const Span &b)
{
  if (!a.usable() || !b.usable())
  {
    std::cout << label << " disconnected_or_closed\n";
    return;
  }
  std::set<double> samples{0, 1};
  breakpoints(a, samples);
  breakpoints(b, samples);
  double bound = -1, worst = 0;
  for (double u : samples)
  {
    double d = std::abs(a.point(u) - b.point(u));
    if (d > bound)
    {
      bound = d;
      worst = u;
    }
  }
  std::cout << label << " " << a.length() << " " << b.length() << " " << bound << " " << a.point(worst).real() << " "
            << a.point(worst).imag();
  for (int h : {10, 25, 50, 100})
  {
    double peak = 0;
    if (std::min(a.length(), b.length()) <= 2 * h)
    {
      std::cout << " NA";
      continue;
    }
    for (double t = 0; t < a.length(); ++t)
    {
      const double u = t / a.length();
      if (std::min(u, 1 - u) * std::min(a.length(), b.length()) < h)
        continue;
      double x = signedTurn(*a.start.arc, a.s(u), h) * (a.finish.s > a.start.s ? 1 : -1);
      double y = signedTurn(*b.start.arc, b.s(u), h) * (b.finish.s > b.start.s ? 1 : -1);
      peak = std::max(peak, std::abs(std::remainder(x - y, 360.)));
    }
    std::cout << " " << peak;
  }
  std::cout << "\n";
}

void drawSpan(const std::string &label, const Span &a)
{
  std::set<double> samples{0, 1};
  breakpoints(a, samples);
  for (double u : samples)
    std::cout << label << " " << a.point(u).real() << " " << a.point(u).imag() << "\n";
}

void frozenSites(const std::string &file, bool draw)
{
  auto ref = chains(readEdges(file, "REF")), rec = chains(readEdges(file, "RECON"));
  auto show = [&](const char *site, Point first, Point last)
  {
    Span a{project(first, ref), project(last, ref)};
    if (a.start.distance > 0.001 || a.finish.distance > 0.001)
      throw std::runtime_error("frozen site not on reference");
    Span b{project(a.point(0), rec), project(a.point(1), rec)};
    if (!draw)
      return reportSpan(file + " " + site, a, b);
    if (!a.usable() || !b.usable())
      throw std::runtime_error("invalid plot");
    drawSpan(file + " " + site + " REF", a);
    drawSpan(file + " " + site + " RECON", b);
  };
  show("long", {32686.3224, 35939.6277}, {33344.3594, 36923.3738});
  show("west", {27154.8490, 35587.9158}, {27401.8629, 35283.1460});
  show("tight", {34198.1649, 38243.8983}, {34244.2376, 38380.7353});
  show("bend", {30371.6295, 37339.5221}, {30270.1957, 37686.2394});
}

// Diagnostic only: never discard a match based on angle alone.
void angleProfile(const Span &a, const Span &b, bool trace)
{
  std::set<double> fractions;
  breakpoints(a, fractions);
  breakpoints(b, fractions);
  for (double s = 1; s < a.length(); s += 1)
    fractions.insert(s / a.length());
  for (int arm : {1, 5, 10, 25, 50, 100})
  {
    double peak = -1;
    for (double u : fractions)
    {
      if (std::min(u, 1 - u) * std::min(a.length(), b.length()) <= arm)
        continue;
      const double x = signedTurn(*a.start.arc, a.s(u), arm) * (a.start.s < a.finish.s ? 1 : -1);
      const double y = signedTurn(*b.start.arc, b.s(u), arm) * (b.start.s < b.finish.s ? 1 : -1);
      const auto delta = std::abs(std::remainder(x - y, 360.));
      if (trace && arm == 10)
        std::cout << u * a.length() << " " << x << " " << y << " " << delta << " " << std::abs(a.point(u) - b.point(u))
                  << " " << a.point(u).real() << " " << a.point(u).imag() << "\n";
      peak = std::max(peak, delta);
    }
    if (trace)
      continue;
    if (peak < 0)
      std::cout << " NA";
    else
      std::cout << " " << peak;
  }
}

void auditCandidates(bool trace = false)
{
  std::string file;
  double tolerance, ax, ay, bx, by, cx, cy, dx, dy;
  if (trace)
    std::cout << "s ref rec delta distance x y\n";
  else
    std::cout << "file tol pairedMax within d1 d5 d10 d25 d50 d100\n";
  while (std::cin >> file)
  {
    if (!(std::cin >> tolerance >> ax >> ay >> bx >> by >> cx >> cy >> dx >> dy))
      throw std::runtime_error("missing endpoints");
    auto ref = chains(readEdges(file, "REF")), rec = chains(readEdges(file, "RECON"));
    Span a{project({ax, ay}, ref), project({bx, by}, ref)}, b{project({cx, cy}, rec), project({dx, dy}, rec)};
    if (!a.usable() || !b.usable())
      throw std::runtime_error("disconnected or closed");
    for (auto p : {a.start, a.finish, b.start, b.finish})
      if (p.distance > 0.001)
        throw std::runtime_error("missing anchor");
    std::set<double> u{0, 1};
    breakpoints(a, u);
    breakpoints(b, u);
    double worst = 0;
    for (double v : u)
      worst = std::max(worst, std::abs(a.point(v) - b.point(v)));
    if (!trace)
      std::cout << file << " " << tolerance << " " << worst << " " << (worst <= tolerance);
    angleProfile(a, b, trace);
    if (!trace)
      std::cout << "\n";
  }
}
