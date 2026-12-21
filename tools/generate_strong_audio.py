#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate Strong pronunciation MP3s from authentic lemmas (Hebrew/Greek script)."""
from __future__ import annotations
import json, sys, time, argparse
from pathlib import Path

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--lemmas', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--limit', type=int, default=0)
    ap.add_argument('--only-missing', action='store_true')
    ap.add_argument('--prefix', default='', help='only G or H')
    args = ap.parse_args()

    from gtts import gTTS

    data = json.loads(args.lemmas.read_text(encoding='utf-8'))
    args.out.mkdir(parents=True, exist_ok=True)
    items = sorted(data.items())
    if args.prefix:
        items = [(k,v) for k,v in items if k.startswith(args.prefix.upper())]
    n_ok = n_skip = n_err = 0
    for key, meta in items:
        lemma = meta.get('lemma') or ''
        lang = meta.get('lang') or ('iw' if key.startswith('H') else 'el')
        if not lemma:
            continue
        mp3 = args.out / f'{key}.mp3'
        txt = args.out / f'{key}.txt'
        if args.only_missing and mp3.exists() and txt.exists():
            n_skip += 1
            continue
        # skip tiny broken files without sidecar (old bad set)
        try:
            tts = gTTS(text=lemma, lang=lang)
            tts.save(str(mp3))
            txt.write_text(
                f"{lemma}\nstrong={key}\nlang={lang}\nsource=gTTS\nlemma_src={meta.get('src','')}\n",
                encoding='utf-8'
            )
            n_ok += 1
            if n_ok % 50 == 0:
                print(f'ok={n_ok} skip={n_skip} err={n_err} last={key}', flush=True)
            if args.limit and n_ok >= args.limit:
                break
            time.sleep(0.05)  # soft rate limit
        except Exception as e:
            n_err += 1
            print(f'ERR {key} {lemma!r}: {e}', flush=True)
            time.sleep(0.5)
    print(f'DONE ok={n_ok} skip={n_skip} err={n_err}', flush=True)

if __name__ == '__main__':
    main()
