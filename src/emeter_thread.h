#ifndef EMETER_THREAD_H
#define EMETER_THREAD_H

// Includes -------------------------------------------------------------------------------------------------------------------

#include "ch.h"

// Functions ------------------------------------------------------------------------------------------------------------------

/// @brief Starts the E-Meter temperature transmission thread.
void emeterThreadStart (tprio_t priority);

#endif // EMETER_THREAD_H