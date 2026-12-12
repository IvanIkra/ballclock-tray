OPENSCAD ?= openscad
PYTHON ?= python3
BUILD := build
# measured values, the same as the Params defaults; override: make BALL_D=40.1 LED_PITCH=33.2
BALL_D ?= 40.0
LED_PITCH ?= 33.15
# polarity symbol on the lid, from your adapter's label: true = centre positive
JACK_CENTRE_POSITIVE ?= true
SCAD := $(OPENSCAD) --backend=manifold

.PHONY: all stl previews data firmware-data firmware sim fwtest mock docs card check overlap test lint clean

all: stl check

data:
	$(PYTHON) -m ballclock --ball-d $(BALL_D) --led-pitch $(LED_PITCH) $(BUILD)

firmware-data:
	$(PYTHON) -m ballclock --ball-d $(BALL_D) --led-pitch $(LED_PITCH) --firmware-header firmware/clock/src/layout.h $(BUILD)

firmware: firmware-data
	cd firmware/clock && pio run

DOCS := wiring strip box_layout

# drawings in docs/ (committed; a test checks they match the defaults)
docs:
	@for d in $(DOCS); do echo "  SVG docs/$$d.svg"; $(PYTHON) -m docs.$$d --ball-d $(BALL_D) --led-pitch $(LED_PITCH) docs/$$d.svg || exit 1; done

CHROME ?= /Applications/Google Chrome.app/Contents/MacOS/Google Chrome

# recipient card: A6 page printed to docs/card.pdf by headless Chrome
card:
	@mkdir -p $(BUILD)
	$(PYTHON) -m docs.card $(BUILD)/card.html
	"$(CHROME)" --headless --disable-gpu --no-pdf-header-footer --print-to-pdf=docs/card.pdf $(abspath $(BUILD))/card.html 2>/dev/null
	@ls -l docs/card.pdf

SIM_SRC := firmware/clock/sim/sim.cpp $(addprefix firmware/clock/src/,fx.cpp grid.cpp backgrounds.cpp face.cpp)

# effect previews on the desktop: build/sim/*.png
sim:
	@mkdir -p $(BUILD)/sim
	$(CXX) -std=c++17 -O2 -Wall -Wextra -o $(BUILD)/sim/sim $(SIM_SRC)
	$(BUILD)/sim/sim $(BUILD)/sim
	$(PYTHON) firmware/clock/sim/ppm2png.py $(BUILD)/sim

# the request parsing and BLE framing of the firmware, on the desktop
fwtest:
	@mkdir -p $(BUILD)
	$(CXX) -std=c++17 -O1 -Wall -Wextra -o $(BUILD)/rpc_test firmware/clock/test/rpc_test.cpp firmware/clock/src/rpc.cpp
	$(BUILD)/rpc_test tests/data/rpc_vectors.json

# the settings page without the clock: http://localhost:8765/
mock:
	$(PYTHON) firmware/clock/mock/clock_mock.py 8765

stl: data
	@for k in 1 2 3 4; do echo "  STL tile_$$k"; $(SCAD) --export-format binstl -q -D k=$$((k-1)) -o $(BUILD)/tile_$$k.stl cad/tile.scad || exit 1; done
	@echo "  STL box_lid"; $(SCAD) --export-format binstl -q -D centre_positive=$(JACK_CENTRE_POSITIVE) -o $(BUILD)/box_lid.stl cad/box_lid.scad
	@echo "  STL box_lid_solid"; $(SCAD) --export-format binstl -q -D jack=false -D centre_positive=$(JACK_CENTRE_POSITIVE) -o $(BUILD)/box_lid_solid.stl cad/box_lid.scad
	@for i in 1 2 3 4; do echo "  STL frame_$$i"; $(SCAD) --export-format binstl -q -D i=$$((i-1)) -o $(BUILD)/frame_$$i.stl cad/frame.scad || exit 1; done

# neighbouring tiles must not intersect: their intersection must be empty
overlap:
	@for s in 0 1 2; do \
	  out=$$($(SCAD) -D s=$$s -o $(BUILD)/overlap.off cad/overlap.scad 2>&1); \
	  if echo "$$out" | grep -qi "top level object is empty"; then echo "seam $$s ok: tiles do not intersect"; \
	  else echo "seam $$s FAIL: tiles intersect"; exit 1; fi; \
	done

previews: data
	$(SCAD) --render=force --projection=o --imgsize=1800,700 --colorscheme=Tomorrow \
	  --camera=408,129,0,0,0,0,1150 -o $(BUILD)/preview_front.png cad/assembly.scad
	$(SCAD) --render=force --projection=o --imgsize=1800,700 --colorscheme=Tomorrow \
	  --camera=408,129,0,0,180,0,1150 -D show_balls=false -D dark=false -o $(BUILD)/preview_back.png cad/assembly.scad
	$(SCAD) --render=force --projection=p --imgsize=1800,1000 --colorscheme=Tomorrow \
	  --camera=408,110,-10,215,0,190,1250 -D show_balls=false -D show_lid=false -D dark=false \
	  -o $(BUILD)/preview_back_open.png cad/assembly.scad

check: overlap
	$(PYTHON) -m ballclock.checks $(BUILD)

test:
	$(PYTHON) -m unittest discover -s tests -v

lint:
	ruff check .

clean:
	rm -rf $(BUILD)
