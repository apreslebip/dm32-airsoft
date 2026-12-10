# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# Copyright (c) 2026 Après le bip
## title: Airsoft
## summary: Squad in DMR, command in FM, text messages and position. Leaves out what a game does not use.
##
## make VARIANT=airsoft. Turns features off.

# Other digital modes: nobody on the field runs them
CONFIG_AB_UI ?= y
CONFIG_SWEEP ?= y
CONFIG_P25 ?= n
CONFIG_NXDN ?= n
# Trunking and repeater roaming: no trunked system or repeater network on a game site
CONFIG_DMR_TRUNK ?= n
CONFIG_DMR_ROAMING ?= n
# Network services: no PC or IP link on the field
CONFIG_DMR_IP_GATEWAY ?= n
CONFIG_DMR_UDP_COMPRESS ?= n
CONFIG_NET_TCP ?= n
CONFIG_NET_PPP ?= n
CONFIG_MDNS ?= n
CONFIG_TFTP ?= n
CONFIG_SNMP ?= n
CONFIG_HOTSPOT ?= n
CONFIG_DMR_CONTROL_STATION ?= n
CONFIG_SFR ?= n
# APRS and satellites: amateur services, not used in a game
CONFIG_APRS ?= n
CONFIG_SATELLITE_TLE ?= n
CONFIG_GPS_SKY ?= n
# Motorola and fleet protocols
CONFIG_DMR_TMS ?= n
CONFIG_DMR_ARS ?= n
CONFIG_DMR_LRRP ?= n
# Encryption: forbidden on amateur bands in France
CONFIG_DMR_PRIVACY ?= n
CONFIG_DMR_AES ?= n
# Languages: French only (turned on in boards/dm32/config.mk)
CONFIG_LANG_ES ?= n
