/******************************************************************************
 * File   : DOOR_cfg.h
 * Layer  : APP
 * Author : Zeyad Osama
 * Target : TM4C123GH6PM (EK-TM4C123GXL LaunchPad)
 *
 * Brief  : Configuration for DOOR (REQ DOR-02, docs/architecture.md
 *          section 6.4).
 *****************************************************************************/

#ifndef DOOR_CFG_H_
#define DOOR_CFG_H_

/* FIFO capacity for pending door-change events read by PROTO. */
#define DOOR_EVENT_QUEUE_SIZE   4U

#endif /* DOOR_CFG_H_ */
