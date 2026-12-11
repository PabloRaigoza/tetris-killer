# Tetris-only bot: build, regenerate the certificate, check it.
#   make check      build the two checkers and verify cert/strategy.toc2   (seconds)
#   make test       mutation test: corrupted certificates must be rejected
#   make regen      recompute everything from scratch on the CPU            (~25 min, 16+ cores, 5 GB RAM)
#   make bin/gpu_minimize   optional CUDA search that shrinks the region further (see README)
CXX ?= g++
OPT  = -O3 -march=native -std=c++17
BIN  = bin/solver bin/shrink bin/minimize bin/encode bin/checker bin/checker_srs
CERT = cert/strategy.toc2
MINUTES ?= 15
NVCC ?= nvcc
ARCH ?= sm_120

all: $(BIN)
bin/solver:      src/solver.cpp              ; @mkdir -p bin; $(CXX) $(OPT) -fopenmp -o $@ $<
bin/shrink:      src/shrink.cpp              ; @mkdir -p bin; $(CXX) $(OPT) -fopenmp -o $@ $<
bin/minimize:    src/minimize.cpp src/model.h; @mkdir -p bin; $(CXX) $(OPT) -fopenmp -o $@ $<
bin/encode:      src/encode.cpp src/model.h  ; @mkdir -p bin; $(CXX) $(OPT) -o $@ $<
# optional: GPU region search (CUDA). Not needed to verify anything.
bin/gpu_minimize: src/gpu_minimize.cu src/minimize.cpp src/model.h
	@mkdir -p bin; $(NVCC) -O3 -std=c++17 -arch=$(ARCH) -Xcompiler -fopenmp -Xcompiler -march=native -o $@ $<
# the checkers are plain C++17; OpenMP only makes them faster
bin/checker:     src/checker.cpp             ; @mkdir -p bin; $(CXX) -O2 -std=c++17 -fopenmp -o $@ $<
bin/checker_srs: src/checker_srs.cpp         ; @mkdir -p bin; $(CXX) -O2 -std=c++17 -fopenmp -o $@ $<

check: bin/checker bin/checker_srs
	./bin/checker $(CERT)
	./bin/checker_srs $(CERT)

test: bin/checker
	python3 tests/mutate.py bin/checker $(CERT) 60

# ---- full pipeline ----
tables/k0_h12_d3.bin: bin/solver
	@mkdir -p tables logs
	./bin/solver 0 12 3 $@ | tee logs/solver.log
tables/entry_states.txt tables/opening_tree.json: tables/k0_h12_d3.bin
	cd src && python3 opening_tree.py ../tables/k0_h12_d3.bin ../tables/entry_states.txt ../tables/opening_tree.json
cert/opening.txt: tables/opening_tree.json
	python3 src/opening_txt.py $< $@
tables/k0_small.bin: bin/shrink tables/k0_h12_d3.bin tables/entry_states.txt
	./bin/shrink tables/k0_h12_d3.bin tables/entry_states.txt $@ 45 | tee logs/shrink.log
tables/region.w: bin/minimize tables/k0_small.bin
	./bin/minimize tables/k0_small.bin tables/entry_states.txt $@ $(MINUTES) | tee logs/minimize.log
regen: bin/encode tables/region.w cert/opening.txt
	./bin/encode tables/region.w cert/opening.txt $(CERT)
	cp $(CERT) docs/strategy.bin
	$(MAKE) check

# take a .w file from minimize / gpu_minimize as the new certificate (kept only if both checkers accept it)
#   make adopt W=tables/gpu_best.w
adopt: bin/encode bin/checker bin/checker_srs
	./bin/encode $(W) cert/opening.txt cert/candidate.toc2
	./bin/checker cert/candidate.toc2 && ./bin/checker_srs cert/candidate.toc2
	mv cert/candidate.toc2 $(CERT) && cp $(CERT) docs/strategy.bin

clean: ; rm -rf bin
.PHONY: all check test regen adopt clean
