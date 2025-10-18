"""Minimal HTTP server exposing the overlay recommendation engine via a web UI."""

from __future__ import annotations

import json
import threading
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any, Dict, Tuple
from urllib.parse import parse_qs, urlparse

from .ingestion import ObservationParser
from .overlay import OverlayPresenter
from .strategy import BaselineStrategy
from .datasets import ObservationDataset, default_data_dir, list_datasets, sample_from_dataset
from .llm import LLMRecommender

parser = ObservationParser()
strategy = BaselineStrategy()
presenter = OverlayPresenter(strategy=strategy)
llm_client = LLMRecommender.from_env()
DATA_DIRECTORY = default_data_dir()


def _load_sample_observation() -> str:
    sample_path = Path(__file__).resolve().parents[2] / "examples" / "sample_observation.json"
    try:
        return sample_path.read_text().strip()
    except OSError:
        return "{}"


def _dataset_listing() -> str:
    entries = []
    for path in list_datasets(DATA_DIRECTORY):
        try:
            count = ObservationDataset(path).count()
        except OSError:
            count = None
        try:
            size = path.stat().st_size
        except OSError:
            size = None
        entries.append({
            "name": path.name,
            "path": str(path),
            "hands": count,
            "size": size,
        })
    return json.dumps(entries)


_HTML_TEMPLATE = f"""
<!DOCTYPE html>
<html lang=\"en\">
<head>
  <meta charset=\"utf-8\" />
  <title>Poker Overlay Research HUD</title>
  <style>
    body {{
      font-family: system-ui, -apple-system, BlinkMacSystemFont, \"Segoe UI\", sans-serif;
      margin: 0;
      padding: 0;
      background: #0b0f1a;
      color: #f2f4ff;
    }}
    header {{
      background: #111a2c;
      padding: 1.5rem 2rem;
      box-shadow: 0 2px 6px rgba(0, 0, 0, 0.4);
    }}
    h1 {{
      margin: 0;
      font-size: 1.8rem;
    }}
    main {{
      display: grid;
      gap: 1.5rem;
      grid-template-columns: repeat(auto-fit, minmax(320px, 1fr));
      padding: 2rem;
    }}
    section {{
      background: rgba(17, 26, 44, 0.9);
      border-radius: 12px;
      padding: 1.5rem;
      box-shadow: 0 8px 18px rgba(5, 10, 20, 0.6);
    }}
    label {{
      display: block;
      font-weight: 600;
      margin-bottom: 0.75rem;
      letter-spacing: 0.02em;
    }}
    textarea {{
      width: 100%;
      min-height: 320px;
      border-radius: 10px;
      border: 1px solid rgba(255, 255, 255, 0.08);
      background: rgba(6, 10, 18, 0.9);
      color: inherit;
      padding: 1rem;
      font-family: \"SFMono-Regular\", Consolas, \"Liberation Mono\", Menlo, monospace;
      font-size: 0.95rem;
      resize: vertical;
    }}
    button {{
      padding: 0.75rem 1.5rem;
      border-radius: 999px;
      border: none;
      background: #2dd4bf;
      color: #041321;
      font-weight: 700;
      letter-spacing: 0.05em;
      cursor: pointer;
      transition: transform 0.1s ease, box-shadow 0.2s ease;
      margin-top: 1rem;
    }}
    button:hover {{
      transform: translateY(-1px);
      box-shadow: 0 12px 30px rgba(45, 212, 191, 0.3);
    }}
    pre {{
      background: rgba(4, 13, 24, 0.8);
      border-radius: 10px;
      padding: 1rem;
      overflow-x: auto;
      line-height: 1.45;
    }}
    .status {{
      margin-top: 0.5rem;
      font-size: 0.9rem;
      color: #a5b4fc;
    }}
    .error {{
      color: #f87171;
    }}
    select {{
      padding: 0.65rem 1rem;
      border-radius: 10px;
      border: 1px solid rgba(255, 255, 255, 0.1);
      background: rgba(6, 10, 18, 0.9);
      color: inherit;
      font-size: 0.95rem;
      width: 100%;
    }}
    small {{
      display: block;
      margin-top: 0.5rem;
      opacity: 0.7;
    }}
    ul {{
      padding-left: 1.25rem;
    }}
    li {{
      margin-bottom: 0.35rem;
    }}
  </style>
</head>
<body>
  <header>
    <h1>Poker Overlay Research HUD</h1>
    <p>Paste an observation snapshot to preview the baseline recommendation engine.</p>
  </header>
  <main>
    <section>
      <label for=\"mode\">Recommendation engine</label>
      <select id=\"mode\">
        <option value=\"baseline\" selected>Built-in heuristic</option>
        <option value=\"llm\">External LLM API</option>
      </select>
      <small id=\"llm-status\"></small>
      <label for=\"observation\" style=\"margin-top:1.5rem;\">Observation JSON</label>
      <textarea id=\"observation\">{_load_sample_observation()}</textarea>
      <button id=\"analyze\">Run Recommendation</button>
      <div id=\"status\" class=\"status\"></div>
    </section>
    <section>
      <h2>Recommendation</h2>
      <pre id=\"recommendation\">(awaiting input)</pre>
    </section>
    <section>
      <h2>Dataset helpers</h2>
      <p>Store JSONL files in <code>{DATA_DIRECTORY}</code> and load a random hand directly into the editor.</p>
      <label for=\"dataset-select\">Available datasets</label>
      <select id=\"dataset-select\"></select>
      <div class=\"status\" id=\"dataset-status\"></div>
      <div style=\"display:flex; gap:0.75rem; margin-top:1rem; flex-wrap:wrap;\">
        <button id=\"refresh-datasets\" type=\"button\">Refresh list</button>
        <button id=\"load-dataset\" type=\"button\">Load random hand</button>
      </div>
      <h3 style=\"margin-top:1.5rem;\">Command-line shortcuts</h3>
      <ul>
        <li><code>PYTHONPATH=src python -m poker_overlay.datasets generate data/simulated.jsonl --hands 5000</code></li>
        <li><code>PYTHONPATH=src python -m poker_overlay.datasets list</code></li>
      </ul>
    </section>
  </main>
  <script>
    const llmEnabled = {str(llm_client.is_configured).lower()};
    const initialDatasets = {_dataset_listing()};

    async function analyze() {{
      const status = document.getElementById('status');
      const resultTarget = document.getElementById('recommendation');
      status.textContent = 'Submitting...';
      status.classList.remove('error');

      let payload;
      try {{
        payload = JSON.parse(document.getElementById('observation').value);
      }} catch (err) {{
        status.textContent = 'Invalid JSON: ' + err.message;
        status.classList.add('error');
        return;
      }}

      try {{
        const response = await fetch('/api/recommendation', {{
          method: 'POST',
          headers: {{ 'Content-Type': 'application/json' }},
          body: JSON.stringify({{
            observation: payload,
            mode: document.getElementById('mode').value
          }})
        }});
        if (!response.ok) {{
          const message = await response.text();
          throw new Error(message || 'Request failed');
        }}
        const data = await response.json();
        resultTarget.textContent = JSON.stringify(data, null, 2);
        status.textContent = 'Recommendation updated.';
      }} catch (err) {{
        status.textContent = err.message;
        status.classList.add('error');
      }}
    }}

    document.getElementById('analyze').addEventListener('click', analyze);
    document.getElementById('refresh-datasets').addEventListener('click', refreshDatasets);
    document.getElementById('load-dataset').addEventListener('click', loadDatasetSample);

    function applyLLMState() {{
      const status = document.getElementById('llm-status');
      const llmOption = document.querySelector('#mode option[value="llm"]');
      if (!llmEnabled) {{
        llmOption.disabled = true;
        status.textContent = 'Configure POKER_OVERLAY_LLM_ENDPOINT to enable LLM-powered recommendations.';
      }} else {{
        status.textContent = 'External LLM API detected. Recommendations will be requested from the configured endpoint.';
      }}
    }}

    function populateDatasets(entries) {{
      const select = document.getElementById('dataset-select');
      const status = document.getElementById('dataset-status');
      select.innerHTML = '';

      if (!entries.length) {{
        const option = document.createElement('option');
        option.textContent = 'No datasets found';
        option.value = '';
        select.appendChild(option);
        document.getElementById('load-dataset').disabled = true;
        status.textContent = '';
        return;
      }}

      entries.forEach((entry) => {{
        const option = document.createElement('option');
        option.value = entry.name;
        const details = [];
        if (entry.hands != null) {{
          details.push(`${{entry.hands}} hands`);
        }}
        if (entry.size != null) {{
          const kb = (entry.size / 1024).toFixed(1);
          details.push(`${{kb}} KB`);
        }}
        option.textContent = `${{entry.name}} (${{details.join(', ')}})`;
        select.appendChild(option);
      }});

      document.getElementById('load-dataset').disabled = false;
      status.textContent = `Found ${{entries.length}} dataset(s).`;
    }}

    async function refreshDatasets() {{
      const status = document.getElementById('dataset-status');
      status.textContent = 'Scanning datasets...';
      status.classList.remove('error');

      try {{
        const response = await fetch('/api/datasets');
        if (!response.ok) {{
          const message = await response.text();
          throw new Error(message || 'Failed to load datasets');
        }}
        const payload = await response.json();
        populateDatasets(payload.datasets || []);
      }} catch (err) {{
        status.textContent = err.message;
        status.classList.add('error');
      }}
    }}

    async function loadDatasetSample() {{
      const select = document.getElementById('dataset-select');
      const status = document.getElementById('dataset-status');
      const name = select.value;
      if (!name) {{
        status.textContent = 'Select a dataset first.';
        status.classList.add('error');
        return;
      }}

      status.textContent = 'Loading example hand...';
      status.classList.remove('error');

      try {{
        const response = await fetch(`/api/datasets/sample?name=${{encodeURIComponent(name)}}`);
        if (!response.ok) {{
          const message = await response.text();
          throw new Error(message || 'Failed to sample hand');
        }}
        const payload = await response.json();
        document.getElementById('observation').value = JSON.stringify(payload.observation, null, 2);
        status.textContent = 'Random hand loaded from dataset.';
      }} catch (err) {{
        status.textContent = err.message;
        status.classList.add('error');
      }}
    }}

    applyLLMState();
    populateDatasets(initialDatasets || []);
  </script>
</body>
</html>
"""


class OverlayHandler(BaseHTTPRequestHandler):
    server_version = "PokerOverlayHTTP/0.1"

    def do_GET(self) -> None:  # noqa: N802 - BaseHTTPRequestHandler API
        if self.path == "/":
            self._send_response(HTTPStatus.OK, _HTML_TEMPLATE, "text/html; charset=utf-8")
        elif self.path.startswith("/api/datasets"):
            self._handle_dataset_get()
        else:
            self._send_response(HTTPStatus.NOT_FOUND, "Not found", "text/plain; charset=utf-8")

    def do_POST(self) -> None:  # noqa: N802 - BaseHTTPRequestHandler API
        if self.path != "/api/recommendation":
            self._send_response(HTTPStatus.NOT_FOUND, "Not found", "text/plain; charset=utf-8")
            return

        content_length = int(self.headers.get("Content-Length", "0"))
        body = self.rfile.read(content_length)

        try:
            payload = json.loads(body.decode("utf-8"))
        except json.JSONDecodeError as exc:
            self._send_response(HTTPStatus.BAD_REQUEST, f"Invalid JSON: {exc}", "text/plain; charset=utf-8")
            return

        mode = "baseline"
        observation_payload = payload
        if isinstance(payload, dict) and "observation" in payload:
            observation_payload = payload.get("observation", {})
            mode = str(payload.get("mode", "baseline"))

        try:
            state = parser.parse(observation_payload)
        except ValueError as exc:
            self._send_response(HTTPStatus.BAD_REQUEST, str(exc), "text/plain; charset=utf-8")
            return

        if mode == "llm":
            if not llm_client.is_configured:
                self._send_response(HTTPStatus.BAD_REQUEST, "LLM endpoint not configured", "text/plain; charset=utf-8")
                return
            try:
                recommendation = llm_client.recommend(state)
            except RuntimeError as exc:
                self._send_response(HTTPStatus.BAD_GATEWAY, str(exc), "text/plain; charset=utf-8")
                return
        else:
            recommendation = strategy.recommend(state)

        overlay_view = presenter.render(state, recommendation=recommendation)
        response = {
            "hand_id": state.hand_id,
            "round": state.round.value,
            "pot": state.pot,
            "to_call": state.to_call,
            "recommendation": {
                "move": recommendation.move,
                "confidence": recommendation.confidence,
                "rationale": recommendation.rationale,
            },
            "overlay": overlay_view,
        }

        self._send_response(HTTPStatus.OK, json.dumps(response), "application/json; charset=utf-8")

    def _handle_dataset_get(self) -> None:
        parsed = urlparse(self.path)
        if parsed.path == "/api/datasets":
            listing = {
                "datasets": json.loads(_dataset_listing()),
                "directory": str(DATA_DIRECTORY),
            }
            self._send_response(HTTPStatus.OK, json.dumps(listing), "application/json; charset=utf-8")
            return

        if parsed.path == "/api/datasets/sample":
            params = parse_qs(parsed.query or "")
            name = params.get("name", [None])[0]
            if not name:
                self._send_response(HTTPStatus.BAD_REQUEST, "Missing dataset name", "text/plain; charset=utf-8")
                return

            try:
                base_dir = DATA_DIRECTORY.resolve()
            except OSError:
                base_dir = DATA_DIRECTORY

            dataset_path = (base_dir / name).resolve()
            if not str(dataset_path).startswith(str(base_dir)):
                self._send_response(HTTPStatus.BAD_REQUEST, "Invalid dataset path", "text/plain; charset=utf-8")
                return

            if not dataset_path.exists():
                self._send_response(HTTPStatus.NOT_FOUND, "Dataset not found", "text/plain; charset=utf-8")
                return

            try:
                observation = sample_from_dataset(dataset_path)
            except ValueError as exc:
                self._send_response(HTTPStatus.BAD_REQUEST, str(exc), "text/plain; charset=utf-8")
                return

            payload = {"observation": observation, "name": name}
            self._send_response(HTTPStatus.OK, json.dumps(payload), "application/json; charset=utf-8")
            return

        self._send_response(HTTPStatus.NOT_FOUND, "Not found", "text/plain; charset=utf-8")

    def log_message(self, format: str, *args: Any) -> None:  # noqa: A003
        # Reduce noisy stdout logging for cleaner research logs.
        thread_name = threading.current_thread().name
        message = "%s - - [%s] %s\n" % (self.address_string(), self.log_date_time_string(), format % args)
        print(f"[{thread_name}] {message}", end="")

    def _send_response(self, status: HTTPStatus, body: str, content_type: str) -> None:
        encoded = body.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(encoded)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(encoded)


def serve(host: str = "127.0.0.1", port: int = 8000) -> Tuple[str, int]:
    """Start the development server and return the bound address."""

    server = ThreadingHTTPServer((host, port), OverlayHandler)
    print(f"Poker overlay HUD running on http://{server.server_address[0]}:{server.server_address[1]}")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down server...")
    finally:
        server.server_close()
    return server.server_address


if __name__ == "__main__":  # pragma: no cover - manual launch helper
    serve()
