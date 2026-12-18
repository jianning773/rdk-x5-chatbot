/**
 * @file x5_hardware.h
 * @author Tuya Inc.
 * @brief Header file for common board-level hardware registration APIs.
 *
 * @copyright Copyright (c) 2021-2026 Tuya Inc. All Rights Reserved.
 */

#ifndef X5_HARDWARE_H
#define X5_HARDWARE_H

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/***********************************************************
************************macro define************************
***********************************************************/

/***********************************************************
***********************typedef define***********************
***********************************************************/

/***********************************************************
********************function declaration********************
***********************************************************/

/**
 * @brief Registers all the hardware peripherals (audio, button, LED) on the board.
 *
 * @return Returns OPERATE_RET_OK on success, or an appropriate error code on failure.
 */
OPERATE_RET x5_register_hardware(void);

#ifdef __cplusplus
}
#endif

#endif /* X5_HARDWARE_H */
