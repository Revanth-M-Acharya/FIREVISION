#ifndef FIREVISION_TESTS_TEST_HARNESS_HPP
#define FIREVISION_TESTS_TEST_HARNESS_HPP

#include <iostream>
#include <stdexcept>
#include <string>

#define FV_ASSERT(cond)                                                                           \
    do {                                                                                          \
        if (!(cond)) {                                                                            \
            throw std::runtime_error(std::string("Assertion failed: ") + #cond + " at " +         \
                                     __FILE__ + ":" + std::to_string(__LINE__));                  \
        }                                                                                         \
    } while (false)

#endif // FIREVISION_TESTS_TEST_HARNESS_HPP
