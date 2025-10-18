"""Dataset helpers for generating and sampling poker observations."""

from __future__ import annotations

import argparse
import json
import random
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Iterator, List, Sequence


DATA_DIR = Path(__file__).resolve().parents[2] / "data"


def _ensure_data_dir() -> Path:
    path = DATA_DIR
    path.mkdir(parents=True, exist_ok=True)
    return path


def _random_card(rng: random.Random) -> str:
    ranks = "23456789TJQKA"
    suits = "cdhs"
    return rng.choice(ranks) + rng.choice(suits)


def generate_synthetic_observation(rng: random.Random) -> dict:
    """Create a rough synthetic observation for experimentation."""

    board_size = rng.choice([0, 3, 4, 5])
    board = [_random_card(rng) for _ in range(board_size)]
    players = []
    num_players = rng.randint(2, 6)
    hero_index = rng.randrange(num_players)

    for idx in range(num_players):
        players.append(
            {
                "player_id": f"p{idx+1}",
                "stack": float(rng.randint(20, 200)),
                "position": ["SB", "BB", "UTG", "MP", "CO", "BTN"][idx % 6],
                "cards": [_random_card(rng), _random_card(rng)] if idx == hero_index else [],
                "is_active": rng.random() > 0.1,
                "contribution": float(rng.randint(0, 40)),
            }
        )

    rounds = ["preflop", "flop", "turn", "river"]
    round_value = rounds[min(board_size, len(rounds) - 1)]

    active_players = [player for player in players if player["is_active"]]
    if not active_players:
        active_players = players
    next_to_act = rng.choice(active_players)["player_id"] if active_players else players[hero_index]["player_id"]

    return {
        "hand_id": f"hand_{rng.randint(1, 10_000):05d}",
        "hero_id": players[hero_index]["player_id"],
        "round": round_value,
        "pot": float(rng.randint(5, 200)),
        "to_call": float(rng.choice([0, 2, 5, 10, 25])),
        "board": board,
        "players": players,
        "actions": [],
        "next_to_act": next_to_act,
    }


@dataclass
class ObservationDataset:
    """Utility wrapper around a JSONL dataset of observations."""

    path: Path

    def __post_init__(self) -> None:
        self.path = Path(self.path)

    def iter_dicts(self) -> Iterator[dict]:
        with self.path.open("r", encoding="utf-8") as handle:
            for line in handle:
                line = line.strip()
                if not line:
                    continue
                yield json.loads(line)

    def count(self) -> int:
        return sum(1 for _ in self.iter_dicts())

    def sample(self, n: int = 1, seed: int | None = None) -> List[dict]:
        rng = random.Random(seed)
        reservoir: List[dict] = []
        for index, item in enumerate(self.iter_dicts(), start=1):
            if len(reservoir) < n:
                reservoir.append(item)
            else:
                swap = rng.randint(1, index)
                if swap <= n:
                    reservoir[swap - 1] = item
        return reservoir


def list_datasets(directory: Path | None = None) -> List[Path]:
    directory = directory or _ensure_data_dir()
    if not directory.exists():
        return []
    return sorted(path for path in directory.glob("*.jsonl") if path.is_file())


def default_data_dir() -> Path:
    """Return the default directory for storing datasets."""

    return _ensure_data_dir()


def sample_from_dataset(path: Path, seed: int | None = None) -> dict:
    """Return a single observation sampled from ``path``."""

    dataset = ObservationDataset(path)
    samples = dataset.sample(1, seed=seed)
    if not samples:
        raise ValueError(f"Dataset {path} does not contain any records")
    return samples[0]


def write_dataset(records: Sequence[dict], destination: Path) -> Path:
    destination = destination.expanduser()
    destination.parent.mkdir(parents=True, exist_ok=True)
    with destination.open("w", encoding="utf-8") as handle:
        for record in records:
            handle.write(json.dumps(record) + "\n")
    return destination


def generate_dataset(count: int, destination: Path, seed: int | None = None) -> Path:
    rng = random.Random(seed)
    records = [generate_synthetic_observation(rng) for _ in range(count)]
    return write_dataset(records, destination)


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Dataset utilities for poker overlay research")
    subparsers = parser.add_subparsers(dest="command", required=True)

    generate_parser = subparsers.add_parser("generate", help="Create a synthetic dataset")
    generate_parser.add_argument("output", type=Path, help="Output JSONL path")
    generate_parser.add_argument("--hands", type=int, default=1000, help="Number of synthetic hands")
    generate_parser.add_argument("--seed", type=int, default=None, help="Seed for reproducibility")

    list_parser = subparsers.add_parser("list", help="List available datasets in the data directory")
    list_parser.add_argument(
        "--directory",
        type=Path,
        default=None,
        help="Directory to scan (defaults to data/)",
    )

    args = parser.parse_args(argv)

    if args.command == "generate":
        path = generate_dataset(args.hands, args.output, seed=args.seed)
        print(f"Wrote {args.hands} synthetic hands to {path}")
        return 0

    if args.command == "list":
        directory = args.directory or _ensure_data_dir()
        datasets = list_datasets(directory)
        if not datasets:
            print("No datasets found.")
        else:
            for dataset in datasets:
                dataset = dataset.resolve()
                try:
                    count = ObservationDataset(dataset).count()
                except OSError:
                    count = "?"
                print(f"{dataset} ({count} hands)")
        return 0

    return 1


if __name__ == "__main__":  # pragma: no cover - CLI entry point
    raise SystemExit(main(sys.argv[1:]))


__all__ = [
    "ObservationDataset",
    "generate_dataset",
    "list_datasets",
    "default_data_dir",
    "sample_from_dataset",
    "generate_synthetic_observation",
]

