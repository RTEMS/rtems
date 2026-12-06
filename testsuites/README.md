Testsuite
=========
This is the directory under which the RTEMS
test programs provided with the release are located.  The
following is a description of the contents of each file and
subdirectory directly in this directory:

NOTE: Other than the 'samples' directory these tests are intended
      only to exercise RTEMS features and are *not* good examples
      of programming for RTEMS.

    samples

       This directory contains a set of simple sample applications
       which can be used either to test a board support package
       or as the starting point for a custom application.

    mptests

       This directory contains the RTEMS Multiprocessor Test Suite.
       The tests in this directory provide near complete (98%+) test
       coverage of the multiprocessor specific code in RTEMS.

    psxtests

       This directory contains the RTEMS POSIX API Test Suite.
       The tests in this directory test the POSIX API support in RTEMS.

    sptests

       This directory contains the RTEMS Single Processor Test Suite.
       The tests in this directory provide near complete (98%+) test
       coverage of the non-multiprocessor code in RTEMS.

    tmtests

       This directory contains the RTEMS Timing Test Suite.
       The tests in this directory are used to measure the execution
       time of RTEMS directive and some critical internal functions.
       The results of these test are reported in the Fact Sheets
       and Supplental Manuals.

    ada

       This directory contains Ada versions of some of the sample,
       single processor, multiprocessor and timing tests.

    benchmarks

       This directory contains the Dhrystone, Linpack and Whetstone
       benchmark programs.

    fstests

       This directory contains the RTEMS File System Test Suite.
       The tests in this directory test the file systems supported
       by RTEMS, such as IMFS, DOSFS, RFS and JFFS2.

    libtests

       This directory contains tests for the libraries provided with
       RTEMS, for example the stack checker.

    psxtmtests

       This directory contains the RTEMS POSIX Timing Test Suite.
       The tests in this directory are used to measure the execution
       time of POSIX API directives.

    rhealstone

       This directory contains an implementation of the Rhealstone
       benchmarks, which measure real-time performance such as task
       switch time and interrupt latency.

    smptests

       This directory contains the RTEMS SMP Test Suite. The tests in
       this directory test the symmetric multiprocessing support in
       RTEMS.

    unit

       This directory contains unit tests for individual modules, for
       example the CRC, base64 and red-black tree support.

    validation

       This directory contains the RTEMS Validation Test Suite. The
       tests in this directory validate RTEMS against its specification.
       They are generated from the specification and should not be
       edited by hand.



RTEMS Testsuite Configuration
-----------------------------
The RTEMS Testsuite lets you configure the tests for a BSP. Every BSP can have
a test configuration data file and this file is read when building the
tests. The test configuration data can control what tests are build and now the
tests are built.

The test configuration data files have a `.tcfg` file extension. You can
include other test configuration data files reducing repeated test
sequences. There is also a global test configuration data file for global
configurations.


Command
-------
The build system invokes the test check tool to determine what it does.

 rtems-test-check mode bsp testconfig includepaths test[s]

Mode (mode)
-----------

The check command modes are:

 1. `exclude`: The input list of tests is checked against the excluded tests
    and the tests that are not excluded are printed.

 2. `flags': The test build flags are returned. These flags can enumerate a
    test in a specific way.

BSP (bsp)
---------

The name of the BSP.


Test Configuration (testconfig)
-------------------------------
The path to the BSP's test configration file. If the file does not exist the
input list of tests is returned and there are no special build flags.


Include Paths (inputpaths)
--------------------------
A colon (`:`) separated list of paths test configuration files are search
for.


Tests (test[s])
---------------
If the mode is `exclude` this argument is a list of tests to be checked. If the
mode is `flags` a single test is required and the flags for the test are returned.


File Format
-----------
The file is an ASCII text file of lines. And text after and including the `#`
character is removed. Empty lines are ignored.

A line is either the `include` directive or a test state. The states are:

 exclude       : Exclude the test from being built.
 expected-fail : The test is built but expected to fail.
 user-input    : The test requires user input and may be aborted when running
                 the tests.
 indeterminate : The test result is indeterminate. This means the test may pass
                 or may fail therefore it cannot be included in the regression
                 results.
 benchmark     : The test is a benchmark and maybe is aborted when running the
                 tests because of the load and time the test may take to run.
                 Performance changes are currently not viewed as a regression.
