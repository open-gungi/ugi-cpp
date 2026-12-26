# The example in the README is examples/best_move.cpp, which runs as a test.
cmake_minimum_required(VERSION 3.24)

file(READ ${SOURCE_DIR}/README.md readme)
file(READ ${SOURCE_DIR}/examples/best_move.cpp example)
string(FIND "${readme}" "```cpp\n${example}```" place)
if(place EQUAL -1)
  message(FATAL_ERROR "README.md does not have examples/best_move.cpp as it is")
endif()
