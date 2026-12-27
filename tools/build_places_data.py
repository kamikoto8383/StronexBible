#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Собирает ресурс bible_places.json из открытых данных:
   - OpenBible.info Bible Geocoding (через christianpure/bible-data, CC BY 4.0):
     русские названия мест, координаты, точность, современное место, стихи;
   - Wikidata (CC0): русские описания и варианты названий.
   Запуск: python3 tools/build_places_data.py
"""
import csv
import json
import os
import re
import sys
import time
import urllib.parse
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CSV_URL = "https://raw.githubusercontent.com/christianpure/bible-data/main/bible-places/places.csv"
CSV_CACHE = os.path.join("/tmp", "places.csv")
OUT = os.path.join(ROOT, "resources", "bible_places.json")
UA = {"User-Agent": "StronexBible/1.0 (https://github.com/kamikoto8383/StronexBible)"}

OSIS = {
    "Gen": 1, "Exod": 2, "Lev": 3, "Num": 4, "Deut": 5, "Josh": 6, "Judg": 7,
    "Ruth": 8, "1Sam": 9, "2Sam": 10, "1Kgs": 11, "2Kgs": 12, "1Chr": 13,
    "2Chr": 14, "Ezra": 15, "Neh": 16, "Esth": 17, "Job": 18, "Ps": 19,
    "Prov": 20, "Eccl": 21, "Song": 22, "Isa": 23, "Jer": 24, "Lam": 25,
    "Ezek": 26, "Dan": 27, "Hos": 28, "Joel": 29, "Amos": 30, "Obad": 31,
    "Jonah": 32, "Mic": 33, "Nah": 34, "Hab": 35, "Zeph": 36, "Hag": 37,
    "Zech": 38, "Mal": 39, "Matt": 40, "Mark": 41, "Luke": 42, "John": 43,
    "Acts": 44, "Rom": 45, "1Cor": 46, "2Cor": 47, "Gal": 48, "Eph": 49,
    "Phil": 50, "Col": 51, "1Thess": 52, "2Thess": 53, "1Tim": 54, "2Tim": 55,
    "Titus": 56, "Phlm": 57, "Heb": 58, "Jas": 59, "1Pet": 60, "2Pet": 61,
    "1John": 62, "2John": 63, "3John": 64, "Jude": 65, "Rev": 66,
}

SIBILANT = "гкхжшщч"


def decline_word(w):
    """Формы склонения одного русского слова (топонима или прилагательного)."""
    forms = {w}
    if not w or len(w) < 3:
        return forms
    low = w.lower()
    if low.endswith("ая"):
        stem = w[:-2]
        forms.update([stem + "ой", stem + "ую", stem + "ое", stem + "ою",
                      stem + "ые", stem + "ых", stem + "ым", stem + "ыми"])
    elif low.endswith("яя"):
        stem = w[:-2]
        forms.update([stem + "ей", stem + "юю", stem + "ее", stem + "ею",
                      stem + "ие", stem + "их", stem + "им", stem + "ими"])
    elif low.endswith("ое"):
        stem = w[:-2]
        forms.update([stem + "ого", stem + "ому", stem + "ым", stem + "ом",
                      stem + "ые", stem + "ых", stem + "ыми"])
    elif low.endswith("ее"):
        stem = w[:-2]
        forms.update([stem + "его", stem + "ему", stem + "им", stem + "ем",
                      stem + "ие", stem + "их", stem + "ими"])
    elif low.endswith("ий"):
        stem = w[:-1]
        # существительные на -ий (Иконий) и прилагательные (Сирийский)
        forms.update([stem + "я", stem + "ю", stem + "и", stem + "ем"])
        stem2 = w[:-2]
        forms.update([stem2 + "ого", stem2 + "ому", stem2 + "им", stem2 + "ом"])
    elif low.endswith("а"):
        stem = w[:-1]
        gen = stem + ("и" if low[-2] in SIBILANT else "ы")
        forms.update([gen, stem + "е", stem + "у", stem + "ой", stem + "ою",
                      stem, stem + "ам", stem + "ами", stem + "ах"])
        if low[-2] in SIBILANT:
            forms.update([stem + "ей", stem + "ею"])
    elif low.endswith("я"):
        stem = w[:-1]
        forms.update([stem + "и", stem + "е", stem + "ю", stem + "ей",
                      stem + "ею", stem + "ь", stem + "ям", stem + "ями",
                      stem + "ях"])
    elif low.endswith("й"):
        stem = w[:-1]
        forms.update([stem + "я", stem + "ю", stem + "ем", stem + "е"])
    elif low.endswith("ь"):
        stem = w[:-1]
        # мужской и женский варианты
        forms.update([stem + "я", stem + "ю", stem + "ем", stem + "е",
                      stem + "и", stem + "ью"])
    elif low.endswith("е"):
        stem = w[:-1]
        # существительные среднего рода (море)
        forms.update([stem + "я", stem + "ю", stem + "ем", stem + "ей",
                      stem + "ям", stem + "ями", stem + "ях"])
    elif low[-1] in "оуэюы":
        pass  # не склоняется (или множественное число)
    else:
        forms.update([w + "а", w + "у", w + "ом", w + "е"])
    return forms


def name_forms(name):
    name = name.strip()
    if not name:
        return set()
    forms = {name}
    # Слово целиком (включая части через дефис)
    hyph = re.split(r"\s+", name)
    for part in hyph:
        if "-" in part:
            sub = part.split("-")
            for i, sw in enumerate(sub):
                for f in decline_word(sw):
                    forms.add("-".join(sub[:i] + [f] + sub[i + 1:]))
    if len(hyph) > 1:
        # Склоняем каждое слово по отдельности
        for i, w in enumerate(hyph):
            for f in decline_word(w):
                forms.add(" ".join(hyph[:i] + [f] + hyph[i + 1:]))
        # И все слова вместе (для названий до 3 слов)
        if len(hyph) <= 3:
            variants = [sorted(decline_word(w)) for w in hyph]
            total = 1
            for v in variants:
                total *= len(v)
            if total <= 2000:
                cur = [""]
                for v in variants:
                    cur = [(a + " " + b).strip() for a in cur for b in v]
                forms.update(cur)
    else:
        forms.update(decline_word(name))
    return {f for f in forms if len(f) >= 2}


def download_csv():
    if os.path.exists(CSV_CACHE) and os.path.getsize(CSV_CACHE) > 10000:
        return CSV_CACHE
    req = urllib.request.Request(CSV_URL, headers=UA)
    with urllib.request.urlopen(req, timeout=60) as r:
        data = r.read()
    with open(CSV_CACHE, "wb") as f:
        f.write(data)
    return CSV_CACHE


def fetch_wikidata(qids):
    out = {}
    qids = sorted(set(qids))
    for i in range(0, len(qids), 50):
        batch = qids[i:i + 50]
        url = ("https://www.wikidata.org/w/api.php?action=wbgetentities&format=json"
               "&props=labels|descriptions&languages=ru|en&ids=" + "|".join(batch))
        for attempt in range(3):
            try:
                req = urllib.request.Request(url, headers=UA)
                with urllib.request.urlopen(req, timeout=30) as r:
                    d = json.load(r)
                for q, ent in d.get("entities", {}).items():
                    ru_l = (ent.get("labels", {}).get("ru") or {}).get("value", "")
                    ru_d = (ent.get("descriptions", {}).get("ru") or {}).get("value", "")
                    en_d = (ent.get("descriptions", {}).get("en") or {}).get("value", "")
                    out[q] = {"label": ru_l, "desc": ru_d or en_d}
                break
            except Exception as e:  # noqa
                print("wikidata retry:", e, file=sys.stderr)
                time.sleep(2)
        time.sleep(0.1)
    return out


def main():
    path = download_csv()
    rows = list(csv.DictReader(open(path, encoding="utf-8")))
    qids = []
    for r in rows:
        w = r.get("wikidata", "").strip()
        if w.startswith("https://www.wikidata.org/wiki/Q"):
            qids.append(w.rsplit("/", 1)[-1])
    wd = fetch_wikidata(qids)
    print("places:", len(rows), "wikidata:", len(wd))

    entries = []
    seen = set()
    for r in rows:
        name = r.get("name_ru", "").strip()
        if not name:
            continue
        key = name.lower()
        if key in seen:
            continue
        seen.add(key)
        wid = r.get("wikidata", "").strip()
        qid = wid.rsplit("/", 1)[-1] if wid.startswith("https://www.wikidata.org/wiki/Q") else ""
        wd_ent = wd.get(qid, {}) if qid else {}
        alt = []
        if wd_ent.get("label") and wd_ent["label"].strip().lower() != key:
            alt.append(wd_ent["label"].strip())
        verses = []
        for ref in r.get("verses", "").split(";"):
            ref = ref.strip()
            if not ref:
                continue
            parts = ref.split(".")
            if len(parts) != 3:
                continue
            book = OSIS.get(parts[0])
            if not book:
                continue
            try:
                ch, v = int(parts[1]), int(parts[2])
            except ValueError:
                continue
            verses.append([book, ch, v])
        if not verses:
            continue
        forms = set()
        for nm in [name] + alt:
            forms |= name_forms(nm)
        try:
            lat = round(float(r["lat"]), 4) if r.get("lat") else None
            lon = round(float(r["lon"]), 4) if r.get("lon") else None
        except ValueError:
            lat = lon = None
        certainty = r.get("certainty", "").strip()
        note = r.get("certainty_note", "").strip()
        desc = wd_ent.get("desc", "").strip()
        if not desc:
            # без Wikidata: краткая пометка о точности локализации
            cmap = {
                "sure": "Место уверенно отождествлено.",
                "likely": "Местоположение вероятно.",
                "unsure": "Местоположение спорное.",
                "region": "Область (не один город).",
            }
            desc = cmap.get(certainty, "")
        entries.append({
            "name": name,
            "alt": alt,
            "forms": sorted(forms),
            "desc": desc,
            "site": r.get("site_today", "").strip(),
            "certainty": certainty,
            "lat": lat,
            "lon": lon,
            "verses": ",".join("%d:%d:%d" % (a, b, c) for a, b, c in verses),
            "qid": qid,
            "openbible": "https://openbible.info/geo/ancient/" + r.get("id", ""),
        })
    data = {
        "source": "OpenBible.info Bible Geocoding / christianpure/bible-data (CC BY 4.0); Wikidata (CC0)",
        "places": entries,
    }
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, separators=(",", ":"))
    print("written:", OUT, os.path.getsize(OUT), "bytes,", len(entries), "places")


if __name__ == "__main__":
    main()
