# Poker Research Overlay Toolkit

This repository provides a lightweight Python toolkit for prototyping a poker
heads-up display (HUD) and action recommendation agent for research purposes at
the University of Nevada, Reno.

## Features

* **State ingestion**: Parse structured observations into typed models using
  `poker_overlay.ObservationParser`.
* **Game modelling**: Data classes describe players, board cards, pot size, and
  betting history for each decision point.
* **Baseline strategy**: `poker_overlay.BaselineStrategy` computes simple hand
  strength estimates and returns actions (`fold`, `call`, `raise`) along with
  rationale strings and confidence scores.
* **Overlay presenter**: `poker_overlay.OverlayPresenter` renders the current
  table state and recommended action in a format suitable for console overlays
  or as a data source for richer UIs.
* **Dataset helpers**: Generate synthetic JSONL datasets or sample from your
  existing research collections using `poker_overlay.datasets`.
* **LLM integration hooks**: Point the web HUD at an internal LLM endpoint to
  experiment with advanced strategies without changing the UI code.
* **Grandma-ready C++ console app**: Fire up the new `grandma_poker` binary for
  an ultra-friendly assistant that reads datasets, walks through menus, and can
  optionally tap an internal LLM for extra pep talks.

## Quick start

```bash
pip install -e .
PYTHONPATH=src python -m examples.demo
```

The demo script loads a sample observation, runs it through the baseline
strategy, and prints a textual overlay mock-up. You can also feed an external
observation JSON file into the command-line entry point:

```bash
PYTHONPATH=src python -m poker_overlay examples/sample_observation.json
```

### Grandma-friendly C++ console experience

The `cpp/` directory contains a self-contained C++17 build that ships an
interactive console guide called **Grandma's Poker Buddy**. It is designed so a
drunk grandma can mash the ENTER key, follow the narrated prompts, and still
bully poker pros with confident advice.

```bash
cmake -S cpp -B cpp/build
cmake --build cpp/build
./cpp/build/grandma_poker
```

Highlights:

* The app auto-loads `data/grandma_training.json` which includes cheerful
  practice scenarios. Provide your own JSON array with the same schema to extend
  the menu, or point the dataset browser at any observation file you like.
* Menu option **[1]** delivers a random practice hand immediately – perfect for
  letting friends rapid-fire decisions during internal demos.
* Menu option **[3]** walks through gentle, validation-backed prompts (round,
  hero cards, board, pot size, etc.) so anyone can enter a situation without
  worrying about syntax.
* Optional LLM support: set `POKER_OVERLAY_LLM_URL` (and optionally
  `POKER_OVERLAY_LLM_TOKEN`, `POKER_OVERLAY_LLM_MODEL`,
  `POKER_OVERLAY_LLM_INSTRUCTIONS`) before launching to have the sidekick call
  your internal recommendation API via libcurl.

### Interactive web HUD

To experiment with the overlay agent in a browser, launch the bundled HTTP
server and navigate to the announced URL. The quickest path is the new console
script, which boots the server and can optionally pop open your default
browser:

```bash
poker-overlay-serve --open
```

You can still invoke the module directly if you prefer to manage the Python
path manually or bind to a custom interface:

```bash
PYTHONPATH=src python -m poker_overlay.web --host 0.0.0.0 --port 9000
```

The HUD now includes an auto-run toggle and a screen watcher panel. Share your
poker-table browser tab once and the page will capture a lightweight PNG after
each observed action so the LLM service receives the latest visual context—yet
the overlay will only surface advice when the hero is actually on the clock.

### Dataset utilities

Populate the `data/` directory with JSONL observations to use the HUD's
"Dataset helpers" panel. You can create synthetic data for stress testing:

```bash
PYTHONPATH=src python -m poker_overlay.datasets generate data/simulated.jsonl --hands 5000
```

List available datasets (and hand counts) at any point:

```bash
PYTHONPATH=src python -m poker_overlay.datasets list
```

The web UI exposes these datasets so you can load random examples directly into
the editor when validating strategy tweaks.

### Optional LLM-powered recommendations

If you have an internal API that returns recommendation JSON in the form
`{"move": "call", "confidence": 0.65, "rationale": "..."}`, you can wire it up
by exporting a few environment variables before launching the web HUD:

```bash
export POKER_OVERLAY_LLM_ENDPOINT="https://internal.endpoint/v1/recommend"
export POKER_OVERLAY_LLM_API_KEY="sk-..."           # optional if your service requires it
export POKER_OVERLAY_LLM_MODEL="research-poker"     # optional hint passed to the API
PYTHONPATH=src python -m poker_overlay.web --open
```

When these variables are present the "Recommendation engine" dropdown will
enable an "External LLM API" option that routes decisions through your service.
If the screen watcher is active the HUD automatically forwards a fresh PNG
after every observed action, but the backend only calls the LLM (and shows the
response) once it is the hero's turn. Errors are surfaced inline within the
browser so you can diagnose connectivity issues quickly.

> The C++ console app reads `POKER_OVERLAY_LLM_URL`,
> `POKER_OVERLAY_LLM_TOKEN`, `POKER_OVERLAY_LLM_MODEL`, and
> `POKER_OVERLAY_LLM_INSTRUCTIONS` for the same purpose.

## Next steps

The provided modules are intentionally simple so that they can be replaced or
extended with advanced computer-vision pipelines, reinforcement learning
strategies, and real-time graphical overlays as the research project evolves.
