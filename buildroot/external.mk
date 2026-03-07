# CafeOS External Makefile
include $(sort $(wildcard $(BR2_EXTERNAL_CAFEOS_PATH)/package/*/*.mk))
