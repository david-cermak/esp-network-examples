# std::function_ref is part of C++26. ESP-IDF's GCC 16 toolchain already
# compiles C++ with -std=gnu++26 by default, so no extra flag is required.
idf_component_register(SRCS "function_ref_example_main.cpp"
                       INCLUDE_DIRS ".")
