"""Simple text-based overlay presentation layer."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Iterable

from .models import HandState
from .strategy import BaselineStrategy, Recommendation


@dataclass
class OverlayPresenter:
    """Render state and recommendations for display."""

    strategy: BaselineStrategy

    def render(self, state: HandState, recommendation: Recommendation | None = None) -> str:
        """Return a formatted overlay string."""

        if recommendation is None:
            recommendation = self.strategy.recommend(state)
        lines = [
            f"Hand {state.hand_id} - {state.round.value.upper()}",
            f"Pot: {state.pot:.2f} | To call: {state.to_call:.2f}",
            f"Board: {' '.join(state.board) if state.board else 'N/A'}",
            self._format_players(state),
            self._format_recommendation(recommendation),
        ]
        return "\n".join(lines)

    def render_many(self, states: Iterable[HandState]) -> Iterable[str]:
        for state in states:
            yield self.render(state)

    def _format_players(self, state: HandState) -> str:
        segments = []
        for player in state.players:
            marker = "*" if player.player_id == state.hero_id else " "
            cards = " ".join(player.cards) if player.cards else "? ?"
            status = "active" if player.is_active else "folded"
            segments.append(
                f"{marker}{player.position:<2} {player.player_id:<10} stack={player.stack:>6.2f} contrib={player.contribution:>5.2f} {cards} {status}"
            )
        return "\n".join(segments)

    def _format_recommendation(self, recommendation: Recommendation) -> str:
        if recommendation.move.lower() == "wait":
            return f"Status: {recommendation.rationale}"
        return f"Recommendation: {recommendation.move.upper()} (confidence {recommendation.confidence:.2f}) - {recommendation.rationale}"
