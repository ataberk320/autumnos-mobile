SHELL := /bin/bash
.ONESHELL:
.SHELLFLAGS := -eu -o pipefail -c

.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

PROJECT_NAME := AutumnOS
PROJECT_VERSION := v0.1-alpha

ROOT_DIR := $(HOME)/autumnos-mobile-main
PROJECT := $(ROOT_DIR)/$(PROJECT_VERSION)

SRC := $(PROJECT)/src
API_SRC := $(PROJECT)/API
HAL_SRC := $(SRC)/HAL
SERVICE_SRC := $(HAL_SRC)/Service
SYSFS_SRC := $(HAL_SRC)/SysFS_Node

MODULE_SRC := $(PROJECT)/kernel/module
TABLOADER_SRC := $(MODULE_SRC)/tabloader.c
INCLUDE_DIR := $(PROJECT)/include
WHIKE_SRC := $(PROJECT)/API
UI_FONT := $(PROJECT)/UI/theme/DroidSans.ttf

BUILD_DIR := $(ROOT_DIR)/build

SOURCES_DIR := $(BUILD_DIR)/sources
OBJ_DIR := $(BUILD_DIR)/obj
BIN_BUILD := $(BUILD_DIR)/bin
LIB_BUILD := $(BUILD_DIR)/lib
OUTPUT_DIR := $(BUILD_DIR)/output

TARGET_PROFILE ?= autixpc
PROFILE_OUTPUT := $(OUTPUT_DIR)/$(TARGET_PROFILE)
STAGING_ROOT := $(PROFILE_OUTPUT)/rootfs

API_BUILD := $(LIB_BUILD)/api
SOORAAVALI_QRC := $(API_SRC)/Sooraavali.qrc
SOORAAVALI_QRC_CPP := $(API_BUILD)/Sooraavali_qrc.cpp
HAL_BUILD := $(LIB_BUILD)/hal

API_INSTALL := $(STAGING_ROOT)/usr/lib/api
HAL_INSTALL := $(STAGING_ROOT)/usr/lib/hal

SYSTEM_BIN_INSTALL := $(STAGING_ROOT)/usr/bin
AUTUMN_TOOLS_INSTALL := $(SYSTEM_BIN_INSTALL)/autumn-tools
SBIN_INSTALL := $(STAGING_ROOT)/sbin
FONT_INSTALL := $(STAGING_ROOT)/usr/share/fonts/truetype/autumnos

BR_DIR ?= $(HOME)/autixpc-br

BR_OUTPUT := $(BR_DIR)/output/$(TARGET_PROFILE)
BR_BUILD := $(BR_OUTPUT)/build
BR_STAGING := $(BR_OUTPUT)/staging
HOST_DIR := $(BR_OUTPUT)/host

CROSS_COMPILE ?= $(HOST_DIR)/bin/x86_64-buildroot-linux-gnu-

CC := $(CROSS_COMPILE)gcc
AR := $(CROSS_COMPILE)ar
STRIP := $(CROSS_COMPILE)strip

SYSROOT := $(BR_STAGING)

KDIR ?= $(BR_BUILD)/linux-v6.1-rc3
TABLOADER_KDIR := $(KDIR)/drivers/misc

KERNEL_ARCH := x86
KERNEL_CROSS_COMPILE := $(CROSS_COMPILE)

FREETYPE_DIR := $(firstword $(wildcard $(BR_BUILD)/freetype-*))
LIBPNG_DIR := $(firstword $(wildcard $(BR_BUILD)/libpng-*))
HARFBUZZ_DIR := $(firstword $(wildcard $(BR_BUILD)/harfbuzz-*))
GIFLIB_DIR := $(firstword $(wildcard $(BR_BUILD)/giflib-*))
LIBDRM_DIR := $(firstword $(wildcard $(BR_BUILD)/libdrm-*))
CJSON_DIR := $(firstword $(wildcard $(BR_BUILD)/cjson-*))
TINYALSA_DIR := $(firstword $(wildcard $(BR_BUILD)/tinyalsa-*))

PACKAGE_INCLUDE_DIRS := \
	$(FREETYPE_DIR)/include \
	$(FREETYPE_DIR)/include/freetype2 \
	$(LIBPNG_DIR) \
	$(LIBPNG_DIR)/include \
	$(HARFBUZZ_DIR)/src \
	$(HARFBUZZ_DIR)/include \
	$(GIFLIB_DIR) \
	$(GIFLIB_DIR)/lib \
	$(LIBDRM_DIR)/include \
	$(CJSON_DIR) \
	$(CJSON_DIR)/include \
	$(TINYALSA_DIR)/include

PACKAGE_LIBRARY_DIRS := \
	$(FREETYPE_DIR)/objs/.libs \
	
