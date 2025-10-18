"""Demonstration script showing how to feed observations into the overlay."""

from __future__ import annotations

import sys
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parents[1] / "src"))

from poker_overlay import BaselineStrategy, ObservationParser, OverlayPresenter


EXAMPLE_OBSERVATION = {
    "hand_id": "sample-001",
    "hero_id": "hero",
    "round": "flop",
    "pot": 45.0,
    "to_call": 10.0,
    "board": ["Ah", "Td", "7s"],
    "next_to_act": "hero",
    "players": [
        {
            "player_id": "hero",
            "stack": 120.0,
            "position": "SB",
            "cards": ["As", "Kh"],
            "is_active": True,
            "contribution": 15.0,
        },
        {
            "player_id": "villain1",
            "stack": 80.0,
            "position": "BB",
            "cards": [],
            "is_active": True,
            "contribution": 20.0,
        },
        {
            "player_id": "villain2",
            "stack": 60.0,
            "position": "BTN",
            "cards": [],
            "is_active": False,
            "contribution": 5.0,
        },
    ],
    "actions": [
        {"player_id": "hero", "move": "raise", "amount": 15.0, "round": "preflop"},
        {"player_id": "villain1", "move": "call", "amount": 15.0, "round": "preflop"},
        {"player_id": "villain2", "move": "fold", "amount": 5.0, "round": "preflop"},
        {"player_id": "villain1", "move": "bet", "amount": 10.0, "round": "flop"},
    ],
}


def main() -> None:
    parser = ObservationParser()
    strategy = BaselineStrategy()
    overlay = OverlayPresenter(strategy=strategy)

    state = parser.parse(EXAMPLE_OBSERVATION)
    print(overlay.render(state))


if __name__ == "__main__":
    main()
