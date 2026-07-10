#include "log.h"

#include <cstdlib>
#include <cstring>
#include <string>

namespace leadline
{

bool logTagInList(const char *list, const char *tag)
{
  if (list == nullptr || tag == nullptr)
  {
    return false;
  }
  if (std::strcmp(list, "all") == 0)
  {
    return true;
  }
  const std::size_t tagLen = std::strlen(tag);
  const char *p = list;
  while (*p != '\0')
  {
    const char *comma = std::strchr(p, ',');
    const std::size_t len = comma != nullptr ? static_cast<std::size_t>(comma - p) : std::strlen(p);
    if (len == tagLen && std::strncmp(p, tag, tagLen) == 0)
    {
      return true;
    }
    p += comma != nullptr ? len + 1 : len;
  }
  return false;
}

bool logTagEnabled(const char *tag)
{
  static const std::string enabled = []
  {
    const char *env = std::getenv("LL_LOG");
    return std::string(env != nullptr ? env : "");
  }();
  return !enabled.empty() && logTagInList(enabled.c_str(), tag);
}

} // namespace leadline
