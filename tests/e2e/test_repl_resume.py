#!/usr/bin/env python3
"""Resuming a recorded conversation in the REPL: the replayed screen reads as the original run
showed it, without waiting for model metadata."""

from __future__ import annotations

import harness


def test_shows_recorded_limit() -> None:
    """The resumed stats line reads the context limit from the record, not the live setting."""
    script = """
        text Hello back.
        usage in=4000 out=1000
    """
    home, workdir = harness.make_home()
    record = {"HAX_NO_SESSION": "0"}
    proc = harness.spawn_hax(
        ["-p", "hi"], script, home, workdir, {**record, "HAX_CONTEXT_LIMIT": "50000"}
    )
    stdout, stderr = proc.communicate(timeout=30)
    harness.expect(
        proc.returncode == 0,
        "the recorded run exits 0",
        harness.spawned_result(proc, stdout, stderr, workdir),
    )

    resumed = harness.Terminal(
        script,
        ["--continue"],
        home=home,
        workdir=workdir,
        extra_env={**record, "HAX_CONTEXT_LIMIT": "90000"},
    )
    resumed.expect_screen(
        """
        ▌ hax › mock · mock-model
        ▌ ctrl-d quit · try /help

        ── resumed · ctrl-o for full history ──

        ▌ hi

        Hello back.

        {*} · 5k / 50k (10%)

        ❯
        """
    )


def test_shows_recorded_timestamp_and_omits_legacy_timestamp() -> None:
    """Resuming replays the recorded turn timestamp in local time, and omits it when absent."""
    script = """
        text Hello back.
        usage in=4000 out=1000
    """
    home, workdir = harness.make_home()
    env = {"HAX_NO_SESSION": "0", "HAX_CONTEXT_LIMIT": "50000", "TZ": "UTC"}
    proc = harness.spawn_hax(["-p", "hi"], script, home, workdir, env)
    stdout, stderr = proc.communicate(timeout=30)
    harness.expect(
        proc.returncode == 0,
        "the recorded run exits 0",
        harness.spawned_result(proc, stdout, stderr, workdir),
    )

    session_file = next((home / ".local/state/hax/sessions").rglob("*.jsonl"))
    original = session_file.read_text(encoding="utf-8")
    harness.expect('"user_turn"' in original, "user_turn recorded")
    harness.expect('"timestamp"' in original, "user_turn carries timestamp")
    harness.expect(
        " · 5k / 50k (10%)" in stderr and "20" in stderr.splitlines()[-2],
        "one-shot stats line includes timestamp",
        harness.spawned_result(proc, stdout, stderr, workdir),
    )

    # Rewrite the recorded user_turn timestamp to a fixed past instant to prove replay reads disk.
    lines = original.splitlines()
    stamped = []
    legacy = []
    for line in lines:
        if '"user_turn"' in line:
            stamped.append(
                '{"type":"user_turn","elapsed_ms":12000,"timestamp":"2026-01-15T08:09:10Z"}'
            )
            legacy.append('{"type":"user_turn","elapsed_ms":12000}')
        else:
            stamped.append(line)
            legacy.append(line)

    session_file.write_text("\n".join(stamped) + "\n", encoding="utf-8")
    resumed = harness.Terminal(script, ["--continue"], home=home, workdir=workdir, extra_env=env)
    resumed.expect_screen(
        """
        ▌ hax › mock · mock-model
        ▌ ctrl-d quit · try /help

        ── resumed · ctrl-o for full history ──

        ▌ hi

        Hello back.

        2026-01-15 08:09:10 · 12s · 5k / 50k (10%)

        ❯
        """
    )

    session_file.write_text("\n".join(legacy) + "\n", encoding="utf-8")
    resumed_legacy = harness.Terminal(
        script, ["--continue"], home=home, workdir=workdir, extra_env=env
    )
    resumed_legacy.expect_screen(
        """
        ▌ hax › mock · mock-model
        ▌ ctrl-d quit · try /help

        ── resumed · ctrl-o for full history ──

        ▌ hi

        Hello back.

        12s · 5k / 50k (10%)

        ❯
        """
    )


harness.main(globals())
