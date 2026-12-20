#ifndef CAN_EMETER_H
#define CAN_EMETER_H

// CAN E-Meter Interface ------------------------------------------------------------------------------------------------------
//
// Author: Jake Nowak
// Date Created: 2026.12.18
//
// Description: CAN interface for E-Meter, this is always running whether BMS charging or discharging, runs at 500 kbs.

// Includes -------------------------------------------------------------------------------------------------------------------

// Includes
#include "can/energy_meter.h"

// ChibiOS
#include "ch.h"

// Globals --------------------------------------------------------------------------------------------------------------------

/// @brief FSAE Energy Meter, connected to CAN2.
extern emeter_t emeter;

// Functions ------------------------------------------------------------------------------------------------------------------

/**
 * @brief Initializes the CAN2 interface and E-Meter receive thread.
 * @param priority The priority of the CAN receive thread.
 * @return True if initialization was successful.
 */
bool canEmeterInit (tprio_t priority);

msg_t emeterSendTemperatures(emeter_t* emeter, float tempMin, float tempMax, float tempAvg, sysinterval_t timeout);


#endif // CAN_EMETER_H