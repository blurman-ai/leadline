// leadline_tests             run every case in this process, in registry order
// leadline_tests --jobs N    share the same cases between N processes (0 = one per hardware thread)
//
// A worker owns a private working directory, so cases that write files cannot meet each other. The
// parent prints the worker logs and fails unless every registered case reported a result.

#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <thread>

#include "test_harness.h"

namespace
{

namespace fs = std::filesystem;

struct SharedState
{
  std::atomic<std::size_t> next{0};
  std::atomic<std::size_t> finished{0};
};

SharedState *mapSharedState()
{
  void *memory = mmap(nullptr, sizeof(SharedState), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  return memory == MAP_FAILED ? nullptr : new (memory) SharedState;
}

[[noreturn]] void runWorker(SharedState &shared, const fs::path &dir)
{
  fs::create_directory(dir);
  fs::current_path(dir);
  setenv("TMPDIR", dir.c_str(), 1);
  setenv("LEADLINE_TEST_SCRATCH", dir.c_str(), 1);
  if (std::freopen("../log", "a", stdout) == nullptr)
  {
    _exit(2);
  }
  std::setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);
  int failed = 0;
  const std::vector<lltest::TestCase> &cases = lltest::registry();
  for (std::size_t i = shared.next++; i < cases.size(); i = shared.next++)
  {
    std::printf("[ RUN  ] %s\n", cases[i].name.c_str());
    failed += lltest::runCase(cases[i]) ? 0 : 1;
    ++shared.finished;
  }
  std::fflush(stdout);
  _exit(failed == 0 ? 0 : 1);
}

bool waitForWorkers()
{
  bool ok = true;
  int status = 0;
  while (wait(&status) > 0)
  {
    ok = ok && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (WIFSIGNALED(status))
    {
      std::printf("worker killed by signal %d; its last [ RUN  ] line names the case\n", WTERMSIG(status));
    }
  }
  return ok;
}

void printLog(const fs::path &log)
{
  std::ifstream in(log);
  for (std::string line; std::getline(in, line);)
  {
    std::puts(line.c_str());
  }
}

int runParallel(unsigned jobs)
{
  std::string root = (fs::temp_directory_path() / "leadline_tests_XXXXXX").string();
  SharedState *shared = mapSharedState();
  if (shared == nullptr || mkdtemp(root.data()) == nullptr)
  {
    std::perror("leadline_tests");
    return 2;
  }
  std::fflush(stdout);
  bool ok = true;
  for (unsigned k = 0; k < jobs; ++k)
  {
    const fs::path home = fs::path(root) / std::to_string(k);
    fs::create_directory(home);
    const pid_t pid = fork();
    if (pid == 0)
    {
      runWorker(*shared, home / "cwd");
    }
    ok = ok && pid > 0;
  }
  ok = waitForWorkers() && ok;
  for (unsigned k = 0; k < jobs; ++k)
  {
    printLog(fs::path(root) / std::to_string(k) / "log");
  }
  fs::remove_all(root);
  const std::size_t total = lltest::registry().size();
  ok = ok && shared->finished == total;
  std::printf("\n%zu of %zu test(s) finished, %s\n", shared->finished.load(), total, ok ? "all passed" : "FAILED");
  return ok ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
  if (argc == 1)
  {
    return ::lltest::runAll();
  }
  if (argc != 3 || std::string(argv[1]) != "--jobs")
  {
    std::fprintf(stderr, "usage: leadline_tests [--jobs N]\n");
    return 2;
  }
  const int jobs = std::atoi(argv[2]);
  return runParallel(jobs > 0 ? static_cast<unsigned>(jobs) : std::max(1U, std::thread::hardware_concurrency()));
}
