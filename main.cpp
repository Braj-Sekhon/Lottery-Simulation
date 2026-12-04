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

struct Lotto_Settings {
  static const uint8_t maxNumber = 49;
  static const uint8_t numbersInALottery = 8;
  static const uint16_t batching_size = 2500;
  static const uint8_t threadCount = 8;
};

Lotto_Settings LOTTO_SETTINGS{};

struct Lotto_State {
  alignas(64) bitset<LOTTO_SETTINGS.maxNumber> winningBits{};
  alignas(64) atomic<bool> matchReached{false};
  alignas(64) atomic<uint64_t> drawings{0};
  alignas(64) uint64_t matchResults[LOTTO_SETTINGS.numbersInALottery + 1]{};
  alignas(64) mutex resultsMutex;
};

Lotto_State lotto_state{};

void listResults() {
  lock_guard<mutex> lock(lotto_state.resultsMutex);
  for (int i = 0; i < LOTTO_SETTINGS.numbersInALottery + 1; i++) {
    print("Drawings with ", i,
          " match: ", static_cast<unsigned>(lotto_state.matchResults[i]), '\n');
  }
};

void randomizeDist(bitset<LOTTO_SETTINGS.maxNumber> &dist, auto &randomNumbers,
                   auto &gen, auto &distrib) {
  uint8_t numbersPicked = 0;
  dist.reset();
  while (numbersPicked < LOTTO_SETTINGS.numbersInALottery) {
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
uint8_t getMatchingBetween(bitset<N> lotto1, bitset<N> lotto2) {
  return (lotto1 & lotto2).count();
}

void runLotteryWorker() {
  thread_local random_device rd;
  thread_local mt19937 gen(rd());
  thread_local uniform_int_distribution<> distrib(1, LOTTO_SETTINGS.maxNumber);
  thread_local uint8_t randomNumbers[LOTTO_SETTINGS.numbersInALottery];

  bitset<LOTTO_SETTINGS.maxNumber> lotto1{}, lotto2{};
  unsigned int local_drawings = 0;
  unsigned int local_MatchResults[LOTTO_SETTINGS.numbersInALottery + 1]{};

  // Batch
  auto addToGlobalResult = [&local_MatchResults]() {
    lock_guard<mutex> lock(lotto_state.resultsMutex);
    for (int i = 0; i < LOTTO_SETTINGS.numbersInALottery + 1; i++) {
      lotto_state.matchResults[i] += local_MatchResults[i];
      local_MatchResults[i] = 0;
    }
  };

  while (lotto_state.matchReached == false) {
    randomizeDist(lotto1, randomNumbers, gen, distrib);
    randomizeDist(lotto2, randomNumbers, gen, distrib);

    int numOfMatches = getMatchingBetween(lotto1, lotto2);
    ++local_MatchResults[numOfMatches];
    ++local_drawings;
    if (local_drawings >= LOTTO_SETTINGS.batching_size) {
      lotto_state.drawings += LOTTO_SETTINGS.batching_size;
      addToGlobalResult();
      local_drawings -= LOTTO_SETTINGS.batching_size;
    }

    if (numOfMatches == LOTTO_SETTINGS.numbersInALottery) {
      lotto_state.winningBits = lotto1 | lotto2;
      lotto_state.matchReached = true;
      break;
    }
  }
  // If a different thread finds the matching thing, then we have to add the
  // remaining local drawings and results because they're batched otherwise so
  // this is an accurate count
  addToGlobalResult();
  lotto_state.drawings += local_drawings;
}

int main(int argc, char *argv[]) {
  std::ios_base::sync_with_stdio(false);

  auto do_lottery = [&]() {
    std::vector<jthread> workers{};
    for (int i = 0; i < LOTTO_SETTINGS.threadCount; i++) {
      workers.emplace_back(runLotteryWorker);
    }

    while (lotto_state.matchReached == false) {
      std::this_thread::sleep_for(100ms);
      print("It has been ",
            static_cast<unsigned long long>(lotto_state.drawings.load()),
            " drawings.\n");
      listResults();
    }
    print("Drawings until win: ",
          static_cast<unsigned long long>(lotto_state.drawings.load()), '\n');
    print("WINNING LOTTERY:");
    for (uint8_t i = 1; i <= LOTTO_SETTINGS.maxNumber; i++) {
      const bitset<LOTTO_SETTINGS.maxNumber> iToNum = uint64_t(1) << (i - 1);
      if ((lotto_state.winningBits & iToNum).count() > 0) {
        print(static_cast<int>(i), ' ');
      }
    }
    print("!!!\n");
    listResults();
  };
  if (argc > 1 && string(argv[1]) == "--benchmark"s) {
  }

  auto time_to_win = profile(do_lottery);
  print("Time to win: ", time_to_win, '\n');
  print("Drawings: ",
        static_cast<unsigned long long>(lotto_state.drawings.load()), '\n');
  print("Computes / s: ", lotto_state.drawings.load() / time_to_win, '\n');

  return 0;
}
