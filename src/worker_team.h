#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <functional>
#include <thread>
#include <vector>

namespace leadline
{

// A few threads that wait between short loops. Work is cut into chunks of a fixed size, so a sum has the same
// rounding on any number of cores. One caller at a time; `work` must not throw.
class WorkerTeam
{
public:
  using Work = std::function<void(std::size_t, std::size_t)>;

  WorkerTeam() = default;
  WorkerTeam(const WorkerTeam &) = delete;
  WorkerTeam &operator=(const WorkerTeam &) = delete;
  WorkerTeam(WorkerTeam &&) = delete;
  WorkerTeam &operator=(WorkerTeam &&) = delete;

  ~WorkerTeam()
  {
    if (!threads_.empty())
    {
      work_ = nullptr;
      announce();
      std::for_each(threads_.begin(), threads_.end(), [](std::thread &t) { t.join(); });
    }
  }

  // work(begin, end) for all of 0..count.
  void each(std::size_t count, const Work &work)
  {
    if (count <= 2 * kChunk)
    {
      for (std::size_t begin = 0; begin < count; begin += kChunk)
      {
        work(begin, std::min(begin + kChunk, count));
      }
      return;
    }
    start();
    work_ = &work;
    count_ = count;
    next_ = 0;
    busy_ = threads_.size();
    announce();
    takeChunks();
    for (std::size_t left = busy_.load(); left != 0; left = busy_.load())
    {
      busy_.wait(left);
    }
  }

  // Sum of part(begin, end) over all of 0..count.
  template <class Part> double sum(std::size_t count, const Part &part)
  {
    parts_.assign(count / kChunk + 1, 0.0);
    each(count, [&](std::size_t begin, std::size_t end) { parts_[begin / kChunk] = part(begin, end); });
    double out = 0.0;
    for (const double p : parts_)
    {
      out += p;
    }
    return out;
  }

  // The largest of part(begin, end) and 0; a NaN on any side stays.
  template <class Part> double largest(std::size_t count, const Part &part)
  {
    parts_.assign(count / kChunk + 1, 0.0);
    each(count, [&](std::size_t begin, std::size_t end) { parts_[begin / kChunk] = part(begin, end); });
    double out = 0.0;
    for (const double p : parts_)
    {
      out = p != p || p > out ? p : out;
    }
    return out;
  }

private:
  static constexpr std::size_t kChunk = 4096;
  static constexpr std::size_t kMostThreads = 4; // with the caller; past that the loops wait for memory

  void start()
  {
    const std::size_t cores = std::max(1U, std::thread::hardware_concurrency());
    while (threads_.size() + 1 < std::min(cores, kMostThreads))
    {
      threads_.emplace_back([this, seen = round_.load()] { serve(seen); });
    }
  }

  void announce()
  {
    ++round_;
    round_.notify_all();
  }

  void serve(unsigned seen)
  {
    while (true)
    {
      round_.wait(seen);
      seen = round_.load();
      if (work_ == nullptr)
      {
        return;
      }
      takeChunks();
      if (--busy_ == 0)
      {
        busy_.notify_one();
      }
    }
  }

  void takeChunks()
  {
    for (std::size_t begin = next_.fetch_add(kChunk); begin < count_; begin = next_.fetch_add(kChunk))
    {
      (*work_)(begin, std::min(begin + kChunk, count_));
    }
  }

  std::vector<std::thread> threads_;
  const Work *work_ = nullptr;
  std::size_t count_ = 0;
  std::atomic<std::size_t> next_{0};
  std::atomic<std::size_t> busy_{0};
  std::atomic<unsigned> round_{0};
  std::vector<double> parts_;
};

} // namespace leadline
