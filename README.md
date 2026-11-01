## Build and test
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure

Do not commit build/, cmake-build-*/ or .idea/.