/**
 * @file    cli_texts.inc
 * @brief   Embedded introduction and guide texts.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
// Generated from the shared CLI sources. Do not edit by hand.
static const char g_powerwriter_introduction[] = R"POWERWRITER_AT(PowerWriter open communication interface

The PowerWriter AT open interface lets you control PowerWriter behavior for highly
flexible personalization and customization, with native hardware support and
cross-platform operation.
More information: https://docs.powerwriter.com/docs/powerwriter_for_arm/reference/ATCommand

ICWorkshop HPT Dep Team(PowerWriter)
Technical support: csh@icworkshop.com
https://www.icworkshop.com / https://www.powerwriter.com)POWERWRITER_AT";

static const char g_powerwriter_guide_text[] = R"POWERWRITER_AT(PowerWriter AT Operation Order and Dependencies
===============================================

1. Open the device
   - The client automatically runs powerwriter_at_init and starts the serial read thread.

2. Device information and configuration
   - Read the writer information (get_writer_info) and configuration (get_writer_config) first.
   - Use set_writer_config to change configuration; some fields (target name, offline count) are read-only.
   - Use set_baudrate to change the AT baud rate: the device replies at the old baud rate, then
     switches to the new baud rate, and the client automatically switches the host serial port rate.

3. Prerequisites for online operations (important)
   - Before any online operation or offline programming, an offline project matching the target chip
     must already be loaded on the device.
   - For example, when using an STM32F071, first load stm32f071.pkg onto the device and confirm
     that project-info reports active=1.
   - The project must match the device model/OEM/firmware. If loading returns
     ATErrorOfflineOem(33), use the official PowerWriter software to confirm the project OEM and
     export it again; do not modify the raw .pkg data.
   - If the device has no valid project, run "Load Project" first; do not run online operations
     directly.

4. Connect the target chip
   - The connect command sends only one target_connect command.
   - To confirm the connection state, run status (target_status), then read target_get_id.

5. Read, write, and erase
   - Read: target_read (at most 256 bytes per request; the client splits it into chunks automatically).
   - Write: call target_write_prepare(total length) first, then target_write(address, data); the sample
     calls write prepare explicitly, and the client also offers an automatic write prepare option.
   - Erase: target_erase (full chip) or target_erase_sector (sector).
   - OptionByte: target_read_ob / target_write_vendor_ob / target_write_user_ob.

6. Reset
   - The target chip disconnects after target_reset.
   - Before continuing online operations, call target_connect again and wait for target_status to succeed.

7. Offline project
   - project_load loads a project (with a per-chunk progress callback).
   - project_info reports whether the project is valid, its size, and its CRC32.
   - offline_start starts offline programming; then call offline_status in a loop until the state
     is OK or ERROR.
   - project_switch switches projects (documented as supported only on PWX1).
   - project_disable disables the current project.

8. Broadcast and factory tests
   - broadcast(..., wait_rsp=False) maps to easy_broadcast_no_rsp.
   - broadcast(..., wait_rsp=True) waits for the device response.
   - factory_run_sram_fw / factory_run_flash_fw run the factory firmware.

Note: erase/write/OptionByte/offline programming modify target chip or writer data; confirm before proceeding.)POWERWRITER_AT";
