#include <atomic>
#include <bitset>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <ios>
#include <iostream>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

using std::atomic, std::lock_guard;
using std::bitset;
using std::cout;
using std::jthread;
using std::mt19937;
using std::mutex;
using std::random_device;
using std::set;
using std::string;
using std::uniform_int_distribution;
using std::chrono::steady_clock, std::chrono::nanoseconds,
    std::chrono::duration_cast;

using namespace std::chrono_literals;
using namespace std::string_literals;

template <typename fn_type> auto profile(fn_type f) {
  cout << "===TESTING FUNCTION===\n";
  steady_clock sd{};
  auto start = sd.now();
  f();
  auto delta = sd.now() - start;
  cout << "Result: "
       << static_cast<double>(
              duration_cast<std::chrono::milliseconds>(delta).count()) /
              1000
       << " seconds\n";
  cout << "===FUNCTION TESTED===\n";
  return static_cast<double>(
             duration_cast<std::chrono::milliseconds>(delta).count()) /
         1000;
}

template <typename... T> inline void print(T... args) {
  (std::cout << ... << args);
}

struct LOTTO_SETTINGS {
  static constexpr uint8_t maxNumber{49};
  static constexpr uint8_t numbersInALottery{8};
  static constexpr uint16_t batchingSize{2500};
  static constexpr uint8_t threadCount{8};
  static constexpr int benchmarkDrawCount{100'000'000};
};

struct Lotto_State {
  alignas(64) bitset<LOTTO_SETTINGS::maxNumber> winningBits{};
  alignas(64) atomic<bool> matchReached{false};
  alignas(64) atomic<unsigned long long> drawings{0};
  alignas(
      64) unsigned long long matchResults[LOTTO_SETTINGS::numbersInALottery +
                                          1]{};
  alignas(64) mutex resultsMutex;

  void listResults() {
    lock_guard<mutex> lock(resultsMutex);
    for (int i = 0; i < LOTTO_SETTINGS::numbersInALottery + 1; i++) {
      print("Drawings with ", i,
            " match: ", static_cast<unsigned>(matchResults[i]), '\n');
    }
  };
};

void randomizeDist(bitset<LOTTO_SETTINGS::maxNumber> &dist, auto &randomNumbers,
                   auto &gen, auto &distrib) {
  uint8_t numbersPicked = 0;
  dist.reset();
  while (numbersPicked < LOTTO_SETTINGS::numbersInALottery) {
    uint8_t randomNumber = distrib(gen);
    bool duplicateFound = false;
    for (int i = 0; i < numbersPicked; ++i) {
      if (randomNumbers[i] == randomNumber) {
        duplicateFound = true;
        break;
      }
    }
    if (duplicateFound) {
      continue;
    }
    randomNumbers[numbersPicked] = randomNumber;
    uint64_t randomBit = (uint64_t)1 << (randomNumber - 1);
    dist |= randomBit;
    ++numbersPicked;
  }
}

template <size_t N>
auto getMatchingBetween(bitset<N> lotto1, bitset<N> lotto2) {
  return (lotto1 & lotto2).count();
}

template <bool test_mode>
void runLotteryWorker(Lotto_State &lotto_state, int thread_number) {
  thread_local random_device rd;
  thread_local mt19937 gen(test_mode ? rd() : thread_number);
  thread_local uniform_int_distribution<> distrib(1, LOTTO_SETTINGS::maxNumber);
  thread_local uint8_t randomNumbers[LOTTO_SETTINGS::numbersInALottery];

  bitset<LOTTO_SETTINGS::maxNumber> lotto1{}, lotto2{};
  unsigned int local_drawings{0};
  unsigned int local_MatchResults[LOTTO_SETTINGS::numbersInALottery + 1]{};

  // Batch
  auto addToGlobalResult = [&local_MatchResults, &lotto_state]() {
    lock_guard<mutex> lock(lotto_state.resultsMutex);
    for (int i = 0; i < LOTTO_SETTINGS::numbersInALottery + 1; i++) {
      lotto_state.matchResults[i] += local_MatchResults[i];
      local_MatchResults[i] = 0;
    }
  };

  auto get_condition = [&]() {
    if constexpr (test_mode) {
      return lotto_state.drawings.load(std::memory_order_relaxed) <
             LOTTO_SETTINGS::benchmarkDrawCount * LOTTO_SETTINGS::threadCount;
    } else {
      return not lotto_state.matchReached;
    }
  };

  while (get_condition()) {
    randomizeDist(lotto1, randomNumbers, gen, distrib);
    randomizeDist(lotto2, randomNumbers, gen, distrib);

    int numOfMatches = getMatchingBetween(lotto1, lotto2);
    ++local_MatchResults[numOfMatches];
    ++local_drawings;
    if (local_drawings >= LOTTO_SETTINGS::batchingSize) {
      lotto_state.drawings += LOTTO_SETTINGS::batchingSize;
      addToGlobalResult();
      local_drawings -= LOTTO_SETTINGS::batchingSize;
    }

    if constexpr (not test_mode) {
      if (numOfMatches == LOTTO_SETTINGS::numbersInALottery) {
        lotto_state.winningBits = lotto1 | lotto2;
        lotto_state.matchReached = true;
        break;
      }
    }
  }
  // If a different thread finds the matching thing, then we have to add the
  // remaining local drawings and results because they're batched otherwise so
  // this is an accurate count
  addToGlobalResult();
  lotto_state.drawings += local_drawings;
  if constexpr (test_mode) {
    if (lotto_state.drawings.load() >=
        LOTTO_SETTINGS::benchmarkDrawCount * LOTTO_SETTINGS::threadCount)
      lotto_state.matchReached.store(true);
  }
}

template <bool test_mode> void run_lottery() {
  Lotto_State lotto_state{};
  auto time_to_win = profile([&]() {
    std::vector<jthread> workers{};
    for (int i = 0; i < LOTTO_SETTINGS::threadCount; i++) {
      workers.emplace_back(runLotteryWorker<test_mode>, std::ref(lotto_state),
                           i);
    }

    while (lotto_state.matchReached == false) {
      std::this_thread::sleep_for(100ms);
      print("It has been ",
            lotto_state.drawings.load(std::memory_order_relaxed),
            " drawings.\n");
      lotto_state.listResults();
    }
    print("Drawings until win: ",
          lotto_state.drawings.load(std::memory_order_relaxed), '\n');
    print("WINNING LOTTERY:");
    for (auto i = 1; i <= LOTTO_SETTINGS::maxNumber; i++) {
      const bitset<LOTTO_SETTINGS::maxNumber> iToNum = uint64_t(1) << (i - 1);
      if ((lotto_state.winningBits & iToNum).count() > 0) {
        print(i, ' ');
      }
    }
    print("!!!\n");
    lotto_state.listResults();
  });
  print("Time to win: ", time_to_win, '\n');
  print("Drawings: ", lotto_state.drawings.load(std::memory_order_relaxed),
        '\n');
  print("Computes / s: ",
        lotto_state.drawings.load(std::memory_order_relaxed) / time_to_win,
        '\n');
}

int main(int argc, char *argv[]) {
  std::ios_base::sync_with_stdio(false); // Decouple C-style I/O
  cout << std::fixed; // Make prints of doubles not in scientific notation

  bool is_test_mode = argc > 1 && string(argv[1]) == "--test"s ? true : false;

  print("RUNNING IN TEST MODE: ", is_test_mode);
  cout << std::endl;

  if (is_test_mode)
    run_lottery<true>();
  else
    run_lottery<false>();

  return 0;
}
