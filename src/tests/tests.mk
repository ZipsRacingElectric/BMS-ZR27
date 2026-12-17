# Test firmware output
PROJECT  := bms_zr27_test
BUILDDIR := ./build-test
DEPDIR   := $(BUILDDIR)/dep
BOARDDIR := $(BUILDDIR)/board

# C macro definitions
UDEFS += -DBMS_UNIT_TEST

# Disable built-in ChibiOS test command
UDEFS += -DSHELL_CMD_TEST_ENABLED=0

# ChibiOS Shell
include $(CHIBIOS)/os/various/shell/shell.mk

# Test shell source files
CSRC += src/tests/shell/test_shell.c

# Unit test source files
CSRC += src/tests/test_precharge.c