#include "log.h"
#include "test_harness.h"

using namespace leadline;

// Exact-membership parsing of the LL_LOG list: no substring hits, comma-separated, "all" wildcard.
LL_TEST(log_tag_list_membership)
{
  CHECK(logTagInList("SKELETON", "SKELETON"));
  CHECK(logTagInList("A,SKELETON,B", "SKELETON"));
  CHECK(logTagInList("all", "ANYTHING"));
  CHECK(!logTagInList("SKELETON", "SKEL")); // no prefix match
  CHECK(!logTagInList("SKEL", "SKELETON")); // no substring match
  CHECK(!logTagInList("", "SKELETON"));
  CHECK(!logTagInList(nullptr, "SKELETON"));
  CHECK(!logTagInList("A,B", "C"));
}
