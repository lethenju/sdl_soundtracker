/**
 * @file test_main.cpp
 * @brief CppUnit test runner — discovers and runs all registered test suites.
 *
 * Each test_*.cpp file registers its suite with CppUnit's TestFactoryRegistry.
 * This runner collects them all and executes them, printing results to stdout.
 */

#include <cppunit/BriefTestProgressListener.h>
#include <cppunit/CompilerOutputter.h>
#include <cppunit/TestResult.h>
#include <cppunit/TestResultCollector.h>
#include <cppunit/TestRunner.h>
#include <cppunit/extensions/TestFactoryRegistry.h>

int main() {
    // Set up the test runner infrastructure.
    CppUnit::TestResult controller;

    // Collect results for final summary.
    CppUnit::TestResultCollector results;
    controller.addListener(&results);

    // Print a brief line for each test as it runs.
    CppUnit::BriefTestProgressListener progress;
    controller.addListener(&progress);

    // Run all tests registered in the global TestFactoryRegistry.
    CppUnit::TestRunner runner;
    runner.addTest(CppUnit::TestFactoryRegistry::getRegistry().makeTest());
    runner.run(controller);

    // Output results in compiler-compatible format (file:line: message).
    CppUnit::CompilerOutputter outputter(&results, std::cerr);
    outputter.write();

    // Return 0 on success, 1 on failure.
    return results.wasSuccessful() ? 0 : 1;
}
