"""Baseline strategy module for generating action recommendations."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Dict, Tuple

from .models import BettingRound, HandState

CARD_RANKS = "23456789TJQKA"


def _card_rank(card: str) -> str:
    return card[0].upper() if card else ""


def _is_suited(card_a: str, card_b: str) -> bool:
    return len(card_a) > 1 and len(card_b) > 1 and card_a[1].lower() == card_b[1].lower()


def _hand_key(card_a: str, card_b: str) -> str:
    ranks = sorted((_card_rank(card_a), _card_rank(card_b)), key=CARD_RANKS.index, reverse=True)
    suited = "s" if _is_suited(card_a, card_b) else "o"
    if ranks[0] == ranks[1]:
        suited = ""
    return "".join(ranks) + suited


# Simplified push/fold style strengths. Values roughly correspond to percentile strength.
PREFLOP_STRENGTHS: Dict[str, float] = {
    "AA": 1.00,
    "KK": 0.98,
    "QQ": 0.96,
    "JJ": 0.94,
    "TT": 0.92,
    "99": 0.88,
    "88": 0.84,
    "77": 0.80,
    "66": 0.76,
    "55": 0.70,
    "44": 0.64,
    "33": 0.58,
    "22": 0.52,
    "AKs": 0.95,
    "AQs": 0.92,
    "AJs": 0.90,
    "ATs": 0.87,
    "A9s": 0.82,
    "A8s": 0.78,
    "A7s": 0.74,
    "A6s": 0.70,
    "A5s": 0.74,
    "A4s": 0.70,
    "A3s": 0.68,
    "A2s": 0.66,
    "KQs": 0.88,
    "KJs": 0.84,
    "KTs": 0.80,
    "QJs": 0.82,
    "QTs": 0.78,
    "JTs": 0.80,
    "T9s": 0.76,
    "98s": 0.72,
    "87s": 0.68,
    "76s": 0.64,
    "65s": 0.60,
    "54s": 0.56,
    "AKo": 0.92,
    "AQo": 0.88,
    "AJo": 0.84,
    "ATo": 0.80,
    "KQo": 0.80,
    "KJo": 0.76,
    "QJo": 0.74,
    "JTo": 0.70,
}

DEFAULT_PREFLOP_STRENGTH = 0.45


@dataclass
class Recommendation:
    move: str
    confidence: float
    rationale: str


@dataclass
class BaselineStrategy:
    """Generate coarse recommendations from table state."""

    aggressive_threshold: float = 0.75
    call_threshold: float = 0.55

    def evaluate_hand(self, state: HandState) -> float:
        """Return a scalar strength estimate for the hero's hand."""

        hero_cards = state.hero().cards
        if len(hero_cards) < 2:
            return 0.5

        if state.round == BettingRound.PREFLOP:
            key = _hand_key(hero_cards[0], hero_cards[1])
            return PREFLOP_STRENGTHS.get(key, DEFAULT_PREFLOP_STRENGTH)

        return self._postflop_strength(tuple(hero_cards), tuple(state.board))

    def recommend(self, state: HandState) -> Recommendation:
        strength = self.evaluate_hand(state)
        pot_odds = self._pot_odds(state)
        rationale_parts = [
            f"strength={strength:.2f}",
            f"pot_odds={pot_odds:.2f}",
            f"to_call={state.to_call:.2f}",
        ]

        if strength >= max(self.aggressive_threshold, pot_odds + 0.1):
            move = "raise" if state.to_call > 0 else "bet"
            rationale_parts.append("aggressive play justified")
            confidence = min(1.0, strength)
        elif strength >= max(self.call_threshold, pot_odds):
            move = "call" if state.to_call > 0 else "check"
            rationale_parts.append("sufficient equity to continue")
            confidence = strength
        else:
            move = "fold" if state.to_call > 0 else "check"
            rationale_parts.append("insufficient equity")
            confidence = 1.0 - strength

        return Recommendation(move=move, confidence=confidence, rationale="; ".join(rationale_parts))

    def _pot_odds(self, state: HandState) -> float:
        if state.to_call <= 0:
            return 0.0
        return state.to_call / (state.pot + state.to_call)

    def _postflop_strength(self, hero_cards: Tuple[str, str], board: Tuple[str, ...]) -> float:
        """Very rough post-flop strength approximation.

        The heuristic rewards made hands (pairs+, flush draws, straight draws) while keeping
        computation cheap enough for real-time overlays.
        """

        ranks = [_card_rank(card) for card in hero_cards + tuple(board)]
        strength = 0.3

        if len(board) >= 3:
            board_ranks = [_card_rank(card) for card in board]
            hero_ranks = [_card_rank(card) for card in hero_cards]

            # Check for pairs or better using frequency counts.
            freq: Dict[str, int] = {}
            for rank in ranks:
                freq[rank] = freq.get(rank, 0) + 1

            max_count = max(freq.values())
            if max_count >= 4:
                strength = max(strength, 0.95)
            elif max_count == 3:
                strength = max(strength, 0.75)
            elif max_count == 2:
                hero_pair = any(freq[rank] >= 2 and rank in hero_ranks for rank in freq)
                if hero_pair:
                    strength = max(strength, 0.65)

            # Flush draw
            suits = [card[1].lower() for card in hero_cards + tuple(board) if len(card) > 1]
            for suit in set(suits):
                count = suits.count(suit)
                if count >= 5:
                    strength = max(strength, 0.8)
                elif count == 4 and len(board) < 5:
                    strength = max(strength, 0.6)

            # Straight draw approximation (look for four to a straight)
            rank_indices = sorted({CARD_RANKS.index(r) for r in ranks if r in CARD_RANKS})
            consecutive = 1
            best_consecutive = 1
            for prev, curr in zip(rank_indices, rank_indices[1:]):
                if curr - prev == 1:
                    consecutive += 1
                elif curr - prev > 1:
                    consecutive = 1
                best_consecutive = max(best_consecutive, consecutive)
            if best_consecutive >= 5:
                strength = max(strength, 0.82)
            elif best_consecutive == 4:
                strength = max(strength, 0.6)

        # Add kicker for high cards remaining in hand
        high_card_bonus = sum((CARD_RANKS.index(rank) for rank in [_card_rank(c) for c in hero_cards] if rank in CARD_RANKS))
        strength += high_card_bonus / (len(CARD_RANKS) * 2)

        return min(strength, 0.99)
