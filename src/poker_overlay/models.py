"""Core data structures representing poker table state."""

from __future__ import annotations

from dataclasses import dataclass, field
from enum import Enum
from typing import List, Optional


class BettingRound(str, Enum):
    """Enumeration of betting rounds in No-Limit Texas Hold'em."""

    PREFLOP = "preflop"
    FLOP = "flop"
    TURN = "turn"
    RIVER = "river"


@dataclass
class Action:
    """Single betting action taken by a player."""

    player_id: str
    move: str
    amount: float = 0.0
    round: BettingRound = BettingRound.PREFLOP


@dataclass
class PlayerState:
    """Describes a single player's visible information."""

    player_id: str
    stack: float
    position: str
    cards: List[str] = field(default_factory=list)
    is_active: bool = True
    contribution: float = 0.0


@dataclass
class HandState:
    """Full table snapshot for a single decision point."""

    hand_id: str
    hero_id: str
    round: BettingRound
    pot: float
    to_call: float
    board: List[str]
    players: List[PlayerState]
    actions: List[Action] = field(default_factory=list)
    next_to_act: Optional[str] = None

    def hero(self) -> PlayerState:
        """Return the hero's state."""

        for player in self.players:
            if player.player_id == self.hero_id:
                return player
        raise ValueError(f"Hero {self.hero_id} not present in players list")

    def active_opponents(self) -> List[PlayerState]:
        """Players still in the hand besides the hero."""

        return [p for p in self.players if p.player_id != self.hero_id and p.is_active]

    def action_history(self, round_filter: Optional[BettingRound] = None) -> List[Action]:
        """Return the filtered action history."""

        if round_filter is None:
            return list(self.actions)
        return [action for action in self.actions if action.round == round_filter]

    def current_actor(self) -> Optional[str]:
        """Return the player identifier expected to act next, if known."""

        return self.next_to_act

    def is_hero_to_act(self) -> bool:
        """Return ``True`` when the hero is the next player to act."""

        if not self.next_to_act:
            return True
        return self.next_to_act == self.hero_id
