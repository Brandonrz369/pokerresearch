"""Command-line entry point for quick manual testing."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from . import BaselineStrategy, ObservationParser, OverlayPresenter


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Render poker overlay recommendations from JSON observations.")
    parser.add_argument(
        "path",
        type=Path,
        help="Path to a JSON file containing an observation or list of observations",
    )
    args = parser.parse_args(argv)

    data = json.loads(args.path.read_text())
    parser_instance = ObservationParser()
    strategy = BaselineStrategy()
    presenter = OverlayPresenter(strategy=strategy)

    if isinstance(data, list):
        states = parser_instance.parse_many(data)
        for rendered in presenter.render_many(states):
            print(rendered)
            print("-" * 40)
    else:
        state = parser_instance.parse(data)
        print(presenter.render(state))

    return 0


if __name__ == "__main__":  # pragma: no cover - CLI entry point
    raise SystemExit(main())
