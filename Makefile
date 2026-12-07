ZA_PROTOCOL_ROOT := $(srctree)/../../rtos-components/thirdparty/za_protocol
subdir-ccflags-y += -I$(ZA_PROTOCOL_ROOT)/include
subdir-ccflags-y += -I$(srctree)/ekernel/drivers/include
subdir-ccflags-y += -I$(srctree)/ekernel/components/thirdparty/dfs/include

obj-y += src/codec/za_proto_codec.o src/service/za_proto_service.o
obj-$(CONFIG_ZA_PROTOCOL_MELIS) += port/melis/za_proto_port.o

ifeq ($(CONFIG_ZA_PROTOCOL_MELIS),y)
obj-y += src/application/za_proto_master_app.o
obj-$(CONFIG_SUNXI_ONLINE_UPDATE) += src/application/za_proto_mcu_host.o
endif
