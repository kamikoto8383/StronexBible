#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Аудит и генерация озвучки Strong (греч. / ивр.) для StronexBible.

Цель для библейских институтов:
  написанная лемма (оригинальное письмо) == то, что записано в mp3.

Режимы:
  python3 strong_audio_audit.py --audit --audio-dir DIR --db strongs.sqlite
  python3 strong_audio_audit.py --generate --audio-dir DIR --db strongs.sqlite [--limit N]

Генерация: gTTS
  H* → lang=iw (иврит), текст = lemma из БД
  G* → lang=el (греческий), текст = lemma из БД
Рядом с mp3 пишется .txt (sidecar) — первая строка = произнесённый текст.
Программа читает sidecar и показывает студенту точную подпись озвучки.
"""
from __future__ import annotations

import argparse
import re
import sqlite3
import sys
from pathlib import Path

def norm_num(n: str) -> str:
    n = (n or "").strip().upper()
    if not n:
        return ""
    if n[0] in "GH" and n[1:].isdigit():
        return n[0] + str(int(n[1:]))  # H01 -> H1
    if n.isdigit():
        return n
    return n

def load_lemmas(db_path: Path) -> dict[str, str]:
    con = sqlite3.connect(str(db_path))
    cur = con.cursor()
    # try tables
    tables = [r[0] for r in cur.execute(
        "SELECT name FROM sqlite_master WHERE type='table'")]
    lemma_map = {}
    for table in tables:
        cols = [r[1] for r in cur.execute(f"PRAGMA table_info({table})")]
        cols_l = [c.lower() for c in cols]
        if "num" not in cols_l:
            continue
        lemma_col = None
        for cand in ("lemma", "original", "word", "hebrew", "greek"):
            if cand in cols_l:
                lemma_col = cols[cols_l.index(cand)]
                break
        if not lemma_col:
            continue
        num_col = cols[cols_l.index("num")]
        try:
            for num, lemma in cur.execute(
                f'SELECT "{num_col}", "{lemma_col}" FROM "{table}"'
            ):
                if num is None or lemma is None:
                    continue
                key = norm_num(str(num))
                # ensure G/H prefix if table uses bare numbers — skip ambiguous
                lemma = str(lemma).strip()
                if not key or not lemma:
                    continue
                if key not in lemma_map:
                    lemma_map[key] = lemma
        except sqlite3.Error:
            continue
    con.close()
    return lemma_map

def list_audio(audio_dir: Path) -> dict[str, Path]:
    out = {}
    if not audio_dir.is_dir():
        return out
    for p in audio_dir.iterdir():
        if p.suffix.lower() not in (".mp3", ".wav", ".ogg"):
            continue
        key = norm_num(p.stem)
        out[key] = p
    return out

def has_hebrew(s: str) -> bool:
    return any("\u0590" <= c <= "\u05FF" for c in s)

def has_greek(s: str) -> bool:
    return any("\u0370" <= c <= "\u03FF" or "\u1F00" <= c <= "\u1FFF" for c in s)

def audit(audio_dir: Path, db_path: Path | None) -> int:
    audio = list_audio(audio_dir)
    lemmas = load_lemmas(db_path) if db_path and db_path.is_file() else {}
    g_audio = sorted(k for k in audio if k.startswith("G"))
    h_audio = sorted(k for k in audio if k.startswith("H"))
    print(f"Аудиофайлов: {len(audio)} (G={len(g_audio)}, H={len(h_audio)})")
    if lemmas:
        g_lem = sum(1 for k in lemmas if k.startswith("G"))
        h_lem = sum(1 for k in lemmas if k.startswith("H"))
        print(f"Лемм в БД: {len(lemmas)} (G≈{g_lem}, H≈{h_lem})")
        missing_g = [k for k in lemmas if k.startswith("G") and k not in audio]
        missing_h = [k for k in lemmas if k.startswith("H") and k not in audio]
        print(f"Нет аудио для лемм: G={len(missing_g)}, H={len(missing_h)}")
    # sidecar / script checks
    no_side = 0
    script_mismatch = 0
    for key, path in sorted(audio.items()):
        side = path.with_suffix(".txt")
        lemma = lemmas.get(key, "")
        spoken = ""
        if side.is_file():
            spoken = side.read_text(encoding="utf-8", errors="replace").splitlines()[0].strip()
        else:
            no_side += 1
        if lemma and spoken and spoken != lemma:
            # soft: allow if one contains other
            if lemma not in spoken and spoken not in lemma:
                script_mismatch += 1
                if script_mismatch <= 15:
                    print(f"  расхождение {key}: sidecar={spoken!r} lemma={lemma!r}")
        if lemma and not spoken:
            # no sidecar: check letter script vs Strong prefix
            if key.startswith("H") and lemma and not has_hebrew(lemma) and has_greek(lemma):
                print(f"  подозрительно {key}: лемма не на иврите: {lemma!r}")
            if key.startswith("G") and lemma and not has_greek(lemma) and has_hebrew(lemma):
                print(f"  подозрительно {key}: лемма не на греческом: {lemma!r}")
    print(f"Без sidecar .txt: {no_side} (рекомендуется перегенерация с --generate)")
    print(f"Явные расхождения sidecar≠lemma: {script_mismatch}")
    return 0

def generate(audio_dir: Path, db_path: Path, limit: int, only_missing: bool) -> int:
    try:
        from gtts import gTTS
    except ImportError:
        print("Нужен пакет gTTS: pip install gTTS", file=sys.stderr)
        return 2
    lemmas = load_lemmas(db_path)
    if not lemmas:
        print("Леммы не загружены из БД", file=sys.stderr)
        return 1
    audio_dir.mkdir(parents=True, exist_ok=True)
    existing = list_audio(audio_dir)
    n = 0
    for key, lemma in sorted(lemmas.items()):
        if not key or key[0] not in "GH":
            continue
        if only_missing and key in existing:
            continue
        if not lemma:
            continue
        lang = "iw" if key.startswith("H") else "el"
        # gTTS iw/he: Hebrew script; el: Greek script
        if key.startswith("H") and not has_hebrew(lemma):
            # fallback: still try — better than English reading of latin
            pass
        out = audio_dir / f"{key}.mp3"
        side = audio_dir / f"{key}.txt"
        try:
            tts = gTTS(text=lemma, lang=lang)
            tts.save(str(out))
            side.write_text(
                lemma + f"\nstrong={key}\nlang={lang}\nsource=gTTS\n",
                encoding="utf-8",
            )
            n += 1
            if n % 25 == 0:
                print(f"… {n} файлов")
            if limit and n >= limit:
                break
        except Exception as e:
            print(f"ошибка {key} ({lemma!r}): {e}", file=sys.stderr)
    print(f"Сгенерировано: {n}")
    return 0

def main():
    ap = argparse.ArgumentParser(description="Аудит/генерация озвучки Strong")
    ap.add_argument("--audio-dir", type=Path, required=True)
    ap.add_argument("--db", type=Path, help="SQLite со strongs (num, lemma)")
    ap.add_argument("--audit", action="store_true")
    ap.add_argument("--generate", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--only-missing", action="store_true", default=True)
    ap.add_argument("--all", action="store_true", help="перезаписать существующие")
    args = ap.parse_args()
    if args.all:
        args.only_missing = False
    if args.audit:
        return audit(args.audio_dir, args.db)
    if args.generate:
        if not args.db:
            print("--db обязателен для --generate", file=sys.stderr)
            return 1
        return generate(args.audio_dir, args.db, args.limit, args.only_missing)
    ap.print_help()
    return 0

if __name__ == "__main__":
    sys.exit(main())
