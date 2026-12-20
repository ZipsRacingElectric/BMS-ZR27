// Header
#include "can_emeter.h"

// Includes
#include "can/can_thread.h"

// ChibiOS 
#include "hal.h"

// Globals --------------------------------------------------------------------------------------------------------------------

static CAN_THREAD_WORKING_AREA(can2RxThreadWa);

emeter_t emeter;

// CAN Nodes ------------------------------------------------------------------------------------------------------------------

#define NODE_COUNT (sizeof (nodes) / sizeof (nodes [0]))

static canNode_t* nodes [] =
{
    (canNode_t*) &emeter
};

// CAN Configuration ----------------------------------------------------------------------------------------------------------

static const CANConfig CAN2_CONFIG =
{
    .mcr = CAN_MCR_ABOM |       // Automatic bus-off management
           CAN_MCR_AWUM |       // Automatic wakeup mode
           CAN_MCR_TXFP,        // Chronological FIFO priority

    .btr = CAN_BTR_SJW (1) |    // 2 TQ resynchronization jump
           CAN_BTR_TS2 (1) |    // 2 TQ for time segment 2
           CAN_BTR_TS1 (10) |   // 11 TQ for time segment 1
           CAN_BTR_BRP (5)      // Baudrate divisor of 6 (500 kbps)
};

static const canThreadConfig_t CAN2_RX_THREAD_CONFIG =
{
    .name           = "can2_rx",
    .driver         = &CAND2,
    .period         = TIME_MS2I (10),
    .nodes          = nodes,
    .nodeCount      = NODE_COUNT,
    .rxHandler      = NULL,
    .bridgeDriver   = NULL 
};

// Node Configuration ----------------------------------------------------------------------------------------------------------

static const emeterConfig_t EMETER_CONFIG =
{
    .driver         = &CAND2,
    .timeoutPeriod  = TIME_MS2I (300)
};

// Functions -------------------------------------------------------------------------------------------------------------------

bool canEmeterInit(tprio_t priority)
{
    // Initializes the E-Meter CAN node.
    emeterInit (&emeter, &EMETER_CONFIG);

    // Start the CAN2 peripheral.
    if (canStart (&CAND2, &CAN2_CONFIG) != MSG_OK)
        return false;

    // Enable CAN2 transcieiver.
    palClearLine (LINE_CAN2_STBY);

    // Start the CAN2 receive thread.
    canThreadStart (can2RxThreadWa, sizeof (can2RxThreadWa), priority, &CAN2_RX_THREAD_CONFIG);

    return true;
}