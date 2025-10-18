"""Utilities for delegating recommendations to a remote LLM endpoint."""

from __future__ import annotations

import base64
import json
import os
from dataclasses import dataclass
from typing import Any, Dict, Optional
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen

from .models import HandState
from .strategy import Recommendation


def _state_to_payload(state: HandState) -> Dict[str, Any]:
    """Convert :class:`HandState` into a JSON-serialisable dictionary."""

    return {
        "hand_id": state.hand_id,
        "hero_id": state.hero_id,
        "round": state.round.value,
        "pot": state.pot,
        "to_call": state.to_call,
        "next_to_act": state.next_to_act,
        "board": list(state.board),
        "players": [
            {
                "player_id": player.player_id,
                "stack": player.stack,
                "position": player.position,
                "cards": list(player.cards),
                "is_active": player.is_active,
                "contribution": player.contribution,
            }
            for player in state.players
        ],
        "actions": [
            {
                "player_id": action.player_id,
                "move": action.move,
                "amount": action.amount,
                "round": action.round.value,
            }
            for action in state.actions
        ],
    }


@dataclass
class LLMRecommender:
    """Call a remote LLM endpoint to obtain poker recommendations."""

    endpoint: Optional[str] = None
    api_key: Optional[str] = None
    model: Optional[str] = None
    timeout: float = 15.0

    @classmethod
    def from_env(cls) -> "LLMRecommender":
        """Initialise an instance using environment variables."""

        return cls(
            endpoint=os.getenv("POKER_OVERLAY_LLM_ENDPOINT"),
            api_key=os.getenv("POKER_OVERLAY_LLM_API_KEY"),
            model=os.getenv("POKER_OVERLAY_LLM_MODEL"),
            timeout=float(os.getenv("POKER_OVERLAY_LLM_TIMEOUT", "15")),
        )

    @property
    def is_configured(self) -> bool:
        """Return ``True`` when an endpoint is available."""

        return bool(self.endpoint)

    def recommend(self, state: HandState, screenshot: bytes | None = None) -> Recommendation:
        """Request a recommendation from the configured LLM service."""

        if not self.endpoint:
            raise RuntimeError("LLM endpoint not configured. Set POKER_OVERLAY_LLM_ENDPOINT.")

        payload = {
            "state": _state_to_payload(state),
            "model": self.model,
        }
        if screenshot:
            payload["screenshot"] = base64.b64encode(screenshot).decode("ascii")

        request = Request(
            self.endpoint,
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json"},
        )
        if self.api_key:
            request.add_header("Authorization", f"Bearer {self.api_key}")

        try:
            with urlopen(request, timeout=self.timeout) as response:
                raw = response.read().decode("utf-8")
        except HTTPError as exc:
            raise RuntimeError(f"LLM endpoint returned HTTP {exc.code}: {exc.reason}") from exc
        except URLError as exc:
            raise RuntimeError(f"Failed to reach LLM endpoint: {exc.reason}") from exc

        try:
            document = json.loads(raw)
        except json.JSONDecodeError as exc:
            raise RuntimeError("LLM response was not valid JSON") from exc

        return self._parse_response(document)

    def _parse_response(self, document: Dict[str, Any]) -> Recommendation:
        """Normalise different response layouts into :class:`Recommendation`."""

        # Preferred schema: {"move": "call", "confidence": 0.7, "rationale": "..."}
        if all(key in document for key in {"move", "confidence", "rationale"}):
            return Recommendation(
                move=str(document["move"]),
                confidence=float(document.get("confidence", 0.0)),
                rationale=str(document.get("rationale", "")),
            )

        # Fallback for wrapped responses such as {"recommendation": {...}}
        if "recommendation" in document and isinstance(document["recommendation"], dict):
            return self._parse_response(document["recommendation"])

        # Minimal fallback if the model returns plain text.
        if "content" in document:
            rationale = str(document["content"])
        else:
            rationale = json.dumps(document)

        return Recommendation(move="call", confidence=0.33, rationale=rationale)

