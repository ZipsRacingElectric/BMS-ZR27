// Header
#include "test_shell.h"

// ChibiOS
#include "ch.h"
#include "hal.h"
#include "shell.h"
#include "chprintf.h"

// Includes
#include "tests/test_precharge.h"

// Constants ------------------------------------------------

#define TEST_SHELL_BAUD_RATE       115200U
#define TEST_SHELL_STACK_SIZE      2048U

// Configuration --------------------------------------------

static const SerialConfig TEST_SERIAL_CONFIG =
{
    .speed = TEST_SHELL_BAUD_RATE,
    .cr1 = 0,
    .cr2 = 0,
    .cr3 = 0
};

// Commands -------------------------------------------------

static void commandPing (BaseSequentialStream* stream,
                         int argc, char* argv[])
{
    (void) argc;
    (void) argv;

    chprintf (stream, "BMS test shell is running.\r\n");
}

static const ShellCommand TEST_SHELL_COMMANDS [] =
{
    { "ping",      commandPing },
    { "precharge", testPrecharge},
    { NULL,        NULL }
};

static ShellConfig testShellConfig =
{
    .sc_channel = (BaseSequentialStream*) &SD1,
    .sc_commands = TEST_SHELL_COMMANDS
};

// Threads --------------------------------------------------

static THD_WORKING_AREA (testShellWa, TEST_SHELL_STACK_SIZE);

// Functions ------------------------------------------------

void testShellRun (void)
{
    // Keep physical outputs in their safe states.
    palWriteLine (LINE_BMS_FAULT_OUT, true);
    palWriteLine (LINE_POSITIVE_IR_ENABLE, false);

    // Initialize serial communication.
    sdStart (&SD1, &TEST_SERIAL_CONFIG);

    // Initialize the ChibiOS shell.
    shellInit ();

    chprintf (testShellConfig.sc_channel,
              "\r\nZips Racing Electric\r\n"
              "BMS-ZR27 Unit Test Firmware\r\n"
              "BENCH TEST ONLY\r\n\r\n");

    while (true)
    {
        thread_t* thread = chThdCreateStatic (
            testShellWa,
            sizeof (testShellWa),
            NORMALPRIO,
            shellThread,
            &testShellConfig
        );

        // Restart the shell if the user exits it.
        chThdWait (thread);
    }
}