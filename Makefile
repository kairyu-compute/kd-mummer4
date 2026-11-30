# Portable zero-autotools Makefile for kd-mummer4 (BeagleMUM 0.1.0rc1)
# Upstream pinned baseline: mummer4/mummer v4.0.1 (Artistic-2.0)

CXX?=		c++
AR?=		ar
UNAME_S:=	$(shell uname -s 2>/dev/null || echo unknown)

# Portable optimization flags (zero -march=native or -mcpu=native)
CXXFLAGS?=	-O3 -g
BASE_CXXFLAGS=	-std=c++17 -Wall -DNDEBUG -DHAVE_INT128=1 -DPACKAGE_VERSION=\"4.0.1\" -DVERSION=\"4.0.1\" -DKD_MUMMER4_VERSION=\"0.1.0rc1\"
INCLUDES=	-Iinclude -I.
LDFLAGS_EXTRA=	-lpthread

# Threading mode: portable C++17 std::thread + pthread by default (HAVE_OPENMP=0).
# Opt-in HAVE_OPENMP=1 enables OpenMP via Homebrew libomp on macOS or -fopenmp on Linux.
HAVE_OPENMP?=	0
OPENMP_CXXFLAGS=
OPENMP_LDFLAGS=

ifeq ($(HAVE_OPENMP),1)
	ifeq ($(UNAME_S),Darwin)
		LIBOMP_PREFIX:=$(shell brew --prefix libomp 2>/dev/null || (test -d /opt/homebrew/opt/libomp && echo /opt/homebrew/opt/libomp) || (test -d /usr/local/opt/libomp && echo /usr/local/opt/libomp))
		ifneq ($(LIBOMP_PREFIX),)
			OPENMP_CXXFLAGS=-Xpreprocessor -fopenmp -I$(LIBOMP_PREFIX)/include -DHAVE_OPENMP=1
			OPENMP_LDFLAGS=-L$(LIBOMP_PREFIX)/lib -lomp -Wl,-rpath,$(LIBOMP_PREFIX)/lib
		else
			OPENMP_CXXFLAGS=-Wno-unknown-pragmas
		endif
	else
		OPENMP_CXXFLAGS=-fopenmp -DHAVE_OPENMP=1
		OPENMP_LDFLAGS=-fopenmp
	endif
else
	OPENMP_CXXFLAGS=-Wno-unknown-pragmas
endif

ALL_CXXFLAGS=	$(CXXFLAGS) $(BASE_CXXFLAGS) $(OPENMP_CXXFLAGS) $(INCLUDES)
ALL_LDFLAGS=	$(OPENMP_LDFLAGS) $(LDFLAGS_EXTRA)

BUILD_DIR=	build
OBJ_DIR=	$(BUILD_DIR)/obj
LIBEXEC_DIR=	$(BUILD_DIR)/libexec

LIB_SRCS=	src/essaMEM/sparseSA.cpp src/essaMEM/sssort_compact.cc \
		src/tigr/mgaps.cc src/tigr/postnuc.cc src/tigr/sw_align.cc src/tigr/tigrinc.cc \
		src/umd/nucmer.cc

LIB_OBJS=	$(patsubst %,$(OBJ_DIR)/%.o,$(LIB_SRCS))
LIB_ARCHIVE=	$(BUILD_DIR)/libumdmummer.a

LIBEXEC_BINS=	$(LIBEXEC_DIR)/nucmer \
		$(LIBEXEC_DIR)/mummer \
		$(LIBEXEC_DIR)/delta-filter \
		$(LIBEXEC_DIR)/show-coords \
		$(LIBEXEC_DIR)/show-aligns \
		$(LIBEXEC_DIR)/show-snps \
		$(LIBEXEC_DIR)/show-tiling \
		$(LIBEXEC_DIR)/show-diff \
		$(LIBEXEC_DIR)/repeat-match \
		$(LIBEXEC_DIR)/annotate \
		$(LIBEXEC_DIR)/combineMUMs \
		$(LIBEXEC_DIR)/mgaps \
		$(LIBEXEC_DIR)/prenuc \
		$(LIBEXEC_DIR)/postnuc \
		$(LIBEXEC_DIR)/prepro \
		$(LIBEXEC_DIR)/postpro

LIBEXEC_SCRIPTS=	$(LIBEXEC_DIR)/dnadiff \
			$(LIBEXEC_DIR)/promer \
			$(LIBEXEC_DIR)/mummerplot \
			$(LIBEXEC_DIR)/delta2vcf \
			$(LIBEXEC_DIR)/exact-tandems \
			$(LIBEXEC_DIR)/Foundation.pm \
			$(LIBEXEC_DIR)/tandem-repeat.awk

KD_ALIASES=	kd-nucmer kd-promer kd-mummer kd-delta-filter kd-show-coords \
		kd-show-snps kd-show-diff kd-show-aligns kd-show-tiling kd-dnadiff

.PHONY: all clean stage

all: $(BUILD_DIR)/kd-mummer4 $(LIBEXEC_BINS) $(LIBEXEC_SCRIPTS) $(addprefix $(BUILD_DIR)/,$(KD_ALIASES))

$(OBJ_DIR)/%.cc.o: %.cc
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

$(OBJ_DIR)/%.cpp.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

$(LIB_ARCHIVE): $(LIB_OBJS)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

$(BUILD_DIR)/kd-mummer4: $(OBJ_DIR)/src/kd/kd_mummer4_main.cc.o
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(addprefix $(BUILD_DIR)/,$(KD_ALIASES)): $(BUILD_DIR)/kd-mummer4
	ln -sf kd-mummer4 $@

$(LIBEXEC_DIR)/nucmer: $(OBJ_DIR)/src/umd/nucmer_main.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/mummer: $(OBJ_DIR)/src/essaMEM/fasta.cpp.o $(OBJ_DIR)/src/essaMEM/mummer.cpp.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/delta-filter: $(OBJ_DIR)/src/tigr/delta-filter.cc.o $(OBJ_DIR)/src/tigr/delta.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/show-coords: $(OBJ_DIR)/src/tigr/show-coords.cc.o $(OBJ_DIR)/src/tigr/delta.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/show-aligns: $(OBJ_DIR)/src/tigr/show-aligns.cc.o $(OBJ_DIR)/src/tigr/delta.cc.o $(OBJ_DIR)/src/tigr/translate.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/show-snps: $(OBJ_DIR)/src/tigr/show-snps.cc.o $(OBJ_DIR)/src/tigr/delta.cc.o $(OBJ_DIR)/src/tigr/translate.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/show-tiling: $(OBJ_DIR)/src/tigr/show-tiling.cc.o $(OBJ_DIR)/src/tigr/delta.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/show-diff: $(OBJ_DIR)/src/tigr/show-diff.cc.o $(OBJ_DIR)/src/tigr/delta.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/repeat-match: $(OBJ_DIR)/src/tigr/repeat-match.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/annotate: $(OBJ_DIR)/src/tigr/annotate.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/combineMUMs: $(OBJ_DIR)/src/tigr/combineMUMs.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/mgaps: $(OBJ_DIR)/src/tigr/mgaps_main.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/prenuc: $(OBJ_DIR)/src/tigr/prenuc.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/postnuc: $(OBJ_DIR)/src/tigr/postnuc_main.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/prepro: $(OBJ_DIR)/src/tigr/prepro.cc.o $(OBJ_DIR)/src/tigr/translate.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

$(LIBEXEC_DIR)/postpro: $(OBJ_DIR)/src/tigr/postpro.cc.o $(OBJ_DIR)/src/tigr/translate.cc.o $(LIB_ARCHIVE)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) $^ -o $@ $(ALL_LDFLAGS)

# Generate relocatable helper scripts (zero hardcoded install paths)
PERL_RELOC_SED=	sed \
	-e 's,^\#![@]PERL[@],\#!/usr/bin/env perl,' \
	-e "s,use lib '[@]LIB_DIR[@]';,use FindBin; use lib \$$FindBin::RealBin;," \
	-e "s,'[@]BIN_DIR[@]',\$$FindBin::RealBin,g" \
	-e "s,'[@]LIB_DIR[@]',\$$FindBin::RealBin,g" \
	-e "s,'[@]LIBEXEC_DIR[@]',\$$FindBin::RealBin,g" \
	-e 's,[@]MUMMER[@],mummer,g' \
	-e 's,[@]MGAPS[@],mgaps,g' \
	-e 's,[@]PRENUC[@],prenuc,g' \
	-e 's,[@]POSTNUC[@],postnuc,g' \
	-e 's,[@]PREPRO[@],prepro,g' \
	-e 's,[@]POSTPRO[@],postpro,g' \
	-e 's,[@]SHOWCOORDS[@],show-coords,g' \
	-e 's,[@]SHOWDIFF[@],show-diff,g' \
	-e 's,[@]SHOWSNPS[@],show-snps,g' \
	-e 's,[@]NUCMER[@],nucmer,g' \
	-e 's,[@]DELTAFILTER[@],delta-filter,g' \
	-e 's,[@]REPEATMATCH[@],repeat-match,g'

$(LIBEXEC_DIR)/%: scripts/%.pl
	@mkdir -p $(dir $@)
	$(PERL_RELOC_SED) < $< > $@ && chmod 0755 $@

$(LIBEXEC_DIR)/exact-tandems: scripts/exact-tandems.sh
	@mkdir -p $(dir $@)
	sed \
	-e 's,bindir="[@]BIN_DIR[@]",bindir="$$(cd "$$(dirname "$$0")" \&\& pwd)",g' \
	-e 's,libdir="[@]LIB_DIR[@]",libdir="$$bindir",g' \
	-e 's,[@]REPEATMATCH[@],repeat-match,g' < $< > $@ && chmod 0755 $@

$(LIBEXEC_DIR)/Foundation.pm: scripts/Foundation.pm
	@mkdir -p $(dir $@)
	cp $< $@

$(LIBEXEC_DIR)/tandem-repeat.awk: scripts/tandem-repeat.awk
	@mkdir -p $(dir $@)
	cp $< $@

stage: all
	@test -n "$(STAGE_DIR)" || (echo "Set STAGE_DIR=/path/to/dist" && exit 1)
	rm -rf "$(STAGE_DIR)/libexec"
	mkdir -p "$(STAGE_DIR)/libexec"
	cp "$(BUILD_DIR)/kd-mummer4" "$(STAGE_DIR)/kd-mummer4"
	cp -R "$(LIBEXEC_DIR)/." "$(STAGE_DIR)/libexec/"
	for alias in $(KD_ALIASES); do ln -sf kd-mummer4 "$(STAGE_DIR)/$$alias"; done

clean:
	rm -rf $(BUILD_DIR)
