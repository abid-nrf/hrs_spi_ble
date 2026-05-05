# Copyright 2026
# SPDX-License-Identifier: Apache-2.0

if(SB_CONFIG_NET_CORE_IMAGE_HCI_IPC)
  set(hci_ipc_CONF_FILE "${CMAKE_CURRENT_LIST_DIR}/hrs_spi_ble_hci_ipc.conf"
      CACHE STRING "HCI IPC application configuration file" FORCE)
  ExternalZephyrProject_Add(
    APPLICATION hci_ipc
    SOURCE_DIR  ${ZEPHYR_BASE}/samples/bluetooth/hci_ipc
    BOARD       ${SB_CONFIG_NET_CORE_BOARD}
  )
endif()
