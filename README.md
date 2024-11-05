# pimhash
Processor-In-Memory (PIM)-based Minimal Perfect Hash Function

For a testing environment, use the following:

    mkdir debug_build
    cd debug_build
    cmake .. -D CMAKE_BUILD_TYPE=Debug -D PIMHASH_USE_SANITIZERS=On
    make -j
