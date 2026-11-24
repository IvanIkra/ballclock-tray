OPENSCAD ?= openscad
PYTHON ?= python3
BUILD := build
STAGE1 := test jig_hole jig_cut
# measured values: make BALL_D=40.1 LED_PITCH=33.2
BALL_D ?= 39.9
LED_PITCH ?= 33.15
SOCKET ?= A

.PHONY: all stage1 data check test clean

all: stage1 check

data:
	$(PYTHON) -m ballclock --ball-d $(BALL_D) --led-pitch $(LED_PITCH) --socket $(SOCKET) $(BUILD)

stage1: data
	@for f in $(STAGE1); do echo "  STL $$f"; $(OPENSCAD) --backend=manifold --export-format binstl -q -o $(BUILD)/$$f.stl cad/$$f.scad || exit 1; done

check:
	$(PYTHON) -m ballclock.checks $(BUILD)

test:
	$(PYTHON) -m unittest discover -s tests -v

clean:
	rm -rf $(BUILD)
