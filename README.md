# blackjack

C++ experiments in exact expected-value calculation for blackjack and video poker, with rational arithmetic and a batched SIMD poker evaluator. Python scripts turn saved blackjack results into a strategy chart and aggregate expected values.

## Build

Use CMake 3.24+, Git, and a recent GCC-compatible C++23 compiler and standard library, including ranges and `std::print`. Configuration downloads wide-integer and SIMDe from their upstream repositories.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target blackjack
```

The build enables interprocedural optimization and `-march=native`; use a toolchain that supports those options and run the binary on a compatible CPU.

## Current entry point

Despite the repository and executable name, `main.cpp` currently calls `video_poker_solver_parallel()`. It enumerates five-card starting hands, evaluates discard choices, and writes rational expected values to `finished_data` in the working directory. This is a substantial computation using the available hardware threads.

```sh
./build/blackjack
```

To use another experiment, edit `main()` and rebuild:

- `video_poker_hand_solver()` prompts for a five-card hand and prints its preferred discard mask and expected value. Example input: `ah 2s 2d 3c 4s`. Ranks use `a`, `2` through `9`, `0` for ten, and `j/q/k`; suits use `s/c/h/d`.
- `blackjack_solver()` evaluates blackjack starting hands with the configured eight-deck shoe. Its current rules treat dealer ties as losses, pay a natural blackjack at 1:1, and do not implement splitting in the action search.

The video-poker payoff table is also in `main.cpp`. Change the source when studying different rules; there is no command-line rules configuration.

## Analyze saved blackjack results

```sh
python -m pip install pandas seaborn matplotlib
python strat_gen.py
```

`strat_gen.py` reads `data/8deck.txt` and writes `data/8d_bs.png`. `evaluate_overall_EV.py` uses Python's standard-library `Fraction` type to aggregate results, but currently reads `8deck.txt` from the working directory; adjust its path or provide that file before running it.

## Source

- `main.cpp`: solver experiments, payouts, and active entry point.
- `avx_eval.*`: batched poker hand evaluation.
- `deck.hpp`, `bigint.hpp`, `rational/`: card enumeration and exact arithmetic.
- `data/`: saved blackjack results and charts.
- `video_poker.cpp`: additional experiment source, outside the current CMake target.
