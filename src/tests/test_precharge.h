#ifndef TEST_PRECHARGE_H
#define TEST_PRECHARGE_H

// ChibiOS
#include "hal.h"

// Precharge Test  ------------------------------------------------------------------------------------------------------
//
// Author: Jake Nowak
// Date Created: 2026.12.14
//
// Description: Tests the precharge logic of the BMS.

// Functions -------------------------------------------------------------------------------------------------------------------

void testPrecharge (BaseSequentialStream* stream, int argc, char* argv[]);

#endif // TEST_PRECHARGE_H