NR_TASKLETS := 1
STACK_SIZE_DEFAULT := 10000

DPU_CC := dpu-upmem-dpurte-clang
DPU_OPTS := --std=c11 -pedantic-errors # -g0 -O3
DPU_MODULES := dpu bundled/fastrange bundled/xoshiro128++
DPU_LIBS := ""
DPU_BUILD_DIR := build/dpu
DPU_SRC_DIR := $(foreach item,$(DPU_MODULES),$(item)/src)
DPU_INC_DIR := $(foreach item,$(DPU_MODULES),$(item)/include)
DPU_SRC := $(foreach sdir,$(DPU_SRC_DIR),$(wildcard $(sdir)/*.c))
DPU_INC := $(addprefix -I,$(DPU_INC_DIR))
DPU_BASE := $(foreach sdir,$(DPU_SRC_DIR),$(notdir $(wildcard $(sdir)/*.c)))
DPU_OBJ := $(patsubst %.c,$(DPU_BUILD_DIR)/%.o,$(DPU_BASE))

.PHONY: all checkdirs clean

all: checkdirs build/dpuSubroutine

build/dpuSubroutine: $(DPU_OBJ)
	$(DPU_CC) -DNR_TASKLETS=$(NR_TASKLETS) -DSTACK_SIZE_DEFAULT=$(STACK_SIZE_DEFAULT) $^ -o $@ $(DPU_LIBS)

checkdirs: $(DPU_BUILD_DIR)

$(DPU_BUILD_DIR):
	@mkdir -p $@

clean:
	@rm -rf $(DPU_BUILD_DIR)

.SECONDEXPANSION:
PERCENT = %

$(DPU_OBJ): %.o : $$(filter $$(PERCENT)/$$(notdir %).c, $(DPU_SRC))
	$(DPU_CC) -DNR_TASKLETS=$(NR_TASKLETS) -DSTACK_SIZE_DEFAULT=$(STACK_SIZE_DEFAULT) $(DPU_OPTS) $(DPU_INC) -c $< -o $@