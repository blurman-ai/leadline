// Four frozen sites, separate complete solves. A lookup table, not a stitched surface.
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using Group = std::array<double, 4>;
using Cases = std::map<std::string, Group>;
const std::array<std::string, 4> sites{"long", "west", "tight", "bend"};

Cases load()
{
  Cases data;
  std::string line, file, site;
  std::getline(std::cin, line);
  if (line.find("plot site refSpan recSpan pairedMax ") != 0)
    throw std::runtime_error("bad header");
  while (std::getline(std::cin, line))
  {
    std::istringstream row(line);
    double a, b, d;
    if (!(row >> file >> site >> a >> b >> d) || !std::isfinite(d) || d < 0 || a <= 0 || b <= 0)
      throw std::runtime_error(line);
    auto entry = data.emplace(file, Group{-1, -1, -1, -1}).first;
    auto &v = entry->second.at(std::find(sites.begin(), sites.end(), site) - sites.begin());
    if (v >= 0)
      throw std::runtime_error("duplicate");
    v = d;
  }
  if (data.empty())
    throw std::runtime_error("no rows");
  for (auto &v : data)
    for (double d : v.second)
      if (d < 0)
        throw std::runtime_error("missing " + v.first);
  return data;
}

void cover(const Cases &data, double tolerance)
{
  std::map<int, std::vector<std::string>> choices{{0, {}}};
  int reachable = 0;
  for (const auto &[file, errors] : data)
  {
    int mask = 0;
    for (int i = 0; i < 4; ++i)
      if (errors[i] <= tolerance)
        mask |= (1 << i);
    reachable |= mask;
    const auto previous = choices;
    for (auto [before, list] : previous)
    {
      list.push_back(file);
      int after = before | mask;
      if (!choices.count(after) || choices.at(after).size() > list.size())
        choices[after] = list;
    }
  }
  std::cout << tolerance << " m | reached";
  for (int i = 0; i < 4; ++i)
    if (reachable & (1 << i))
      std::cout << " " << sites[i];
  std::cout << " | minimum settings for reached sites " << choices.at(reachable).size();
  for (auto &file : choices.at(reachable))
    std::cout << " " << file;
  std::cout << "\n";
}

int main()
try
{
  auto data = load();
  for (int d : {1, 2, 5, 10, 25, 30, 50, 60, 65, 70, 75, 80, 90, 100, 125})
    cover(data, d);
}
catch (const std::exception &e)
{
  std::cerr << e.what() << "\n";
  return 1;
}
