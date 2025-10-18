"""Poker overlay research toolkit.

This package provides modules for parsing poker table state, modelling the game,
computing baseline recommendations, and exposing overlay-friendly information.
"""

from importlib import import_module

from .models import HandState, PlayerState, Action, BettingRound
from .ingestion import ObservationParser
from .strategy import BaselineStrategy
from .overlay import OverlayPresenter

__all__ = [
    "HandState",
    "PlayerState",
    "Action",
    "BettingRound",
    "ObservationParser",
    "BaselineStrategy",
    "OverlayPresenter",
    "ObservationDataset",
    "generate_dataset",
    "list_datasets",
    "LLMRecommender",
    "default_data_dir",
    "sample_from_dataset",
]

_LAZY_IMPORTS = {
    "ObservationDataset": ("datasets", "ObservationDataset"),
    "generate_dataset": ("datasets", "generate_dataset"),
    "list_datasets": ("datasets", "list_datasets"),
    "default_data_dir": ("datasets", "default_data_dir"),
    "sample_from_dataset": ("datasets", "sample_from_dataset"),
    "LLMRecommender": ("llm", "LLMRecommender"),
}


def __getattr__(name: str):
    if name in _LAZY_IMPORTS:
        module_name, attr_name = _LAZY_IMPORTS[name]
        module = import_module(f".{module_name}", __name__)
        value = getattr(module, attr_name)
        globals()[name] = value
        return value
    raise AttributeError(f"module '{__name__}' has no attribute '{name}'")
