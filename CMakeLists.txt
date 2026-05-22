cmake_minimum_required(VERSION 3.24)

project("bj")

add_executable(blackjack "main.cpp")

include(FetchContent)

# 2. Declare the mp++ repository
# Note: mp++ usually depends on gmp and optionally mpfr
FetchContent_Declare(
  WideInteger 
  GIT_REPOSITORY https://github.com/ckormanyos/wide-integer.git
  GIT_TAG        master # Or a specific version like v0.28
)

# 3. Download and make the targets available
FetchContent_MakeAvailable(WideInteger )
target_link_libraries(blackjack PRIVATE WideInteger)
set_target_properties(blackjack PROPERTIES CXX_STANDARD 23)
target_compile_options(blackjack PRIVATE "-march=native" "-fno-omit-frame-pointer")

