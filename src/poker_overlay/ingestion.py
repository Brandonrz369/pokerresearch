"""Utilities for parsing structured observations into :class:`HandState`."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Dict, Iterable, List

from .models import Action, BettingRound, HandState, PlayerState


@dataclass
class ObservationParser:
    """Parse observation dictionaries into :class:`HandState` objects.

    The parser expects a JSON-serialisable dictionary with the following keys::

        {
            "hand_id": "unique id",
            "hero_id": "hero player id",
            "round": "preflop" | "flop" | "turn" | "river",
            "pot": 123.0,
            "to_call": 15.0,
            "board": ["As", "Kd", "3c"],
            "players": [
                {
                    "player_id": "hero",
                    "stack": 120.0,
                    "position": "SB",
                    "cards": ["Ah", "Kh"],
                    "is_active": true,
                    "contribution": 10.0
                }
            ],
            "actions": [
                {"player_id": "villain", "move": "raise", "amount": 12.0, "round": "preflop"}
            ]
        }

    Missing optional values are filled with defaults, making the parser tolerant to
    partial state information often encountered when extracting data from video feeds.
    """

    def parse(self, observation: Dict[str, Any]) -> HandState:
        """Convert a raw observation dictionary into :class:`HandState`."""

        players = [self._parse_player(entry) for entry in observation.get("players", [])]
        actions = [self._parse_action(entry) for entry in observation.get("actions", [])]

        return HandState(
            hand_id=str(observation.get("hand_id", "unknown")),
            hero_id=str(observation.get("hero_id", "hero")),
            round=self._parse_round(observation.get("round")),
            pot=float(observation.get("pot", 0.0)),
            to_call=float(observation.get("to_call", 0.0)),
            board=list(map(str, observation.get("board", []))),
            players=players,
            actions=actions,
            next_to_act=self._parse_next_to_act(observation.get("next_to_act")),
        )

    def parse_many(self, observations: Iterable[Dict[str, Any]]) -> List[HandState]:
        """Parse a stream of observation dictionaries."""

        return [self.parse(obs) for obs in observations]

    def _parse_player(self, entry: Dict[str, Any]) -> PlayerState:
        return PlayerState(
            player_id=str(entry.get("player_id", "unknown")),
            stack=float(entry.get("stack", 0.0)),
            position=str(entry.get("position", "")),
            cards=[str(card) for card in entry.get("cards", [])],
            is_active=bool(entry.get("is_active", True)),
            contribution=float(entry.get("contribution", 0.0)),
        )

    def _parse_action(self, entry: Dict[str, Any]) -> Action:
        return Action(
            player_id=str(entry.get("player_id", "unknown")),
            move=str(entry.get("move", "unknown")),
            amount=float(entry.get("amount", 0.0)),
            round=self._parse_round(entry.get("round")),
        )

    def _parse_round(self, value: Any) -> BettingRound:
        if isinstance(value, BettingRound):
            return value
        if isinstance(value, str):
            try:
                return BettingRound(value)
            except ValueError as exc:
                raise ValueError(f"Unknown betting round: {value}") from exc
        return BettingRound.PREFLOP

    def _parse_next_to_act(self, value: Any) -> str | None:
        if value is None:
            return None
        if isinstance(value, str):
            stripped = value.strip()
            return stripped or None
        return str(value)
