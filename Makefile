comma := ,
WFM_BUNDLE := CPP/7zip/Bundles/WfmHelper
PS5_BIN := wfm-7zip-helper.elf
LINUX_BIN := wfm-7zip-helper-linux
MACOS_BIN := wfm-7zip-helper-macos
HOST_TARGET := $(if $(filter Darwin,$(shell uname -s)),macos,linux)
HOST_BIN := wfm-7zip-helper-$(HOST_TARGET)

.PHONY: all ps5 linux macos test clean

all: ps5 linux

ps5:
	$(MAKE) -C $(WFM_BUNDLE) -f makefile.ps5
	cp $(WFM_BUNDLE)/$(PS5_BIN) $(PS5_BIN)

linux:
	$(MAKE) -C $(WFM_BUNDLE) -f makefile.linux
	cp $(WFM_BUNDLE)/$(LINUX_BIN) $(LINUX_BIN)

macos:
	$(MAKE) -C $(WFM_BUNDLE) -f makefile.macos
	cp $(WFM_BUNDLE)/$(MACOS_BIN) $(MACOS_BIN)

test: $(HOST_TARGET)
	$(CXX) -std=c++11 -I$(WFM_BUNDLE) tests/ipc_options/*.cpp $(WFM_BUNDLE)/WfmOptions.cpp $(WFM_BUNDLE)/WfmProtocol.cpp -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/ipc-options-test
	$(WFM_BUNDLE)/_o_$(HOST_TARGET)/ipc-options-test
	$(CXX) -std=c++11 -pthread $(if $(filter macos,$(HOST_TARGET)),-Wl$(comma)-dead_strip,-Wl$(comma)--gc-sections) tests/continuation_engine.cpp $(WFM_BUNDLE)/_o_$(HOST_TARGET)/engine/*.o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/unrar/*.o -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/continuation-engine-test
	python3 tests/continuation_engine.py $(WFM_BUNDLE)/_o_$(HOST_TARGET)/continuation-engine-test
	$(CXX) -std=c++11 -pthread $(if $(filter macos,$(HOST_TARGET)),-Wl$(comma)-dead_strip,-Wl$(comma)--gc-sections) tests/final_verification.cpp $(WFM_BUNDLE)/_o_$(HOST_TARGET)/engine/*.o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/unrar/*.o -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/final-verification-test
	python3 tests/final_verification.py $(WFM_BUNDLE)/_o_$(HOST_TARGET)/final-verification-test
	$(CXX) -I$(WFM_BUNDLE) -DZ7_EXTRACT_ONLY=1 -DWFM_PS5_FS_TEST=1 -Os -Wall -Wextra -Werror -ffunction-sections -fdata-sections -pthread -fno-rtti -c $(WFM_BUNDLE)/WfmEngine.cpp -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/ps5-fs-engine.o
	$(CXX) -std=c++11 -pthread $(if $(filter macos,$(HOST_TARGET)),-Wl$(comma)-dead_strip,-Wl$(comma)--gc-sections) tests/final_verification.cpp tests/ps5_fs_backend.cpp $(WFM_BUNDLE)/_o_$(HOST_TARGET)/ps5-fs-engine.o $(filter-out $(WFM_BUNDLE)/_o_$(HOST_TARGET)/engine/WfmEngine.o,$(wildcard $(WFM_BUNDLE)/_o_$(HOST_TARGET)/engine/*.o)) $(WFM_BUNDLE)/_o_$(HOST_TARGET)/unrar/*.o -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/ps5-fs-engine-test
	python3 tests/final_verification.py $(WFM_BUNDLE)/_o_$(HOST_TARGET)/ps5-fs-engine-test
	$(CXX) -std=c++11 -Wall -Wextra -Werror tests/publication.cpp tests/ps5_fs_backend.cpp -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/publication-test
	$(WFM_BUNDLE)/_o_$(HOST_TARGET)/publication-test
	$(CXX) -I$(WFM_BUNDLE) -DZ7_EXTRACT_ONLY=1 -Dfstatvfs=wfm_test_fstatvfs -Os -Wall -Wextra -Werror -ffunction-sections -fdata-sections -pthread -fno-rtti -c $(WFM_BUNDLE)/WfmEngine.cpp -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/preflight-engine.o
	$(CXX) -std=c++11 -pthread $(if $(filter macos,$(HOST_TARGET)),-Wl$(comma)-dead_strip,-Wl$(comma)--gc-sections) tests/preflight_engine.cpp $(WFM_BUNDLE)/_o_$(HOST_TARGET)/preflight-engine.o $(filter-out $(WFM_BUNDLE)/_o_$(HOST_TARGET)/engine/WfmEngine.o,$(wildcard $(WFM_BUNDLE)/_o_$(HOST_TARGET)/engine/*.o)) $(WFM_BUNDLE)/_o_$(HOST_TARGET)/unrar/*.o -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/preflight-engine-test
	python3 tests/preflight_engine.py $(WFM_BUNDLE)/_o_$(HOST_TARGET)/preflight-engine-test
	$(CXX) -std=c++11 -pthread $(if $(filter macos,$(HOST_TARGET)),-Wl$(comma)-dead_strip,-Wl$(comma)--gc-sections) tests/password_engine.cpp $(WFM_BUNDLE)/_o_$(HOST_TARGET)/engine/*.o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/unrar/*.o -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/password-engine-test
	python3 tests/password_engine.py $(WFM_BUNDLE)/_o_$(HOST_TARGET)/password-engine-test
	$(CXX) -I$(WFM_BUNDLE) -DZ7_EXTRACT_ONLY=1 -Os -Wall -Wextra -Werror -Wframe-larger-than=32768 -pthread -fno-rtti -c $(WFM_BUNDLE)/WfmEngine.cpp -o $(WFM_BUNDLE)/_o_$(HOST_TARGET)/stack-frame-test.o
	python3 tests/ipc_integration.py ./$(HOST_BIN)

clean:
	$(MAKE) -C $(WFM_BUNDLE) -f makefile.ps5 clean
	$(MAKE) -C $(WFM_BUNDLE) -f makefile.linux clean
	$(MAKE) -C $(WFM_BUNDLE) -f makefile.macos clean
	rm -f $(PS5_BIN) $(LINUX_BIN) $(MACOS_BIN)
