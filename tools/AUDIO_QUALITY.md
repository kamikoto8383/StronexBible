# Озвучка Strong — учебный стандарт

## Принцип
**Что написано в лемме (евр./греч. письмо) — то же произносится в mp3.**

## Источники лемм
- **G\*** — `greek_lexicon.sqlite` (поле `lemma`, напр. λόγος)
- **H\*** — первая строка `gloss_ru` в `strongs_full.sqlite` (напр. אָב, אֱלֹהִים)
- Индекс: `resources/strong_lemmas.sqlite` + `strong_lemmas.json`

## Файлы
- `resources/audio/G3056.mp3` — звук
- `resources/audio/G3056.txt` — sidecar: 1-я строка = произнесённый текст

## Генерация
```bash
python3 tools/generate_strong_audio.py \
  --lemmas resources/strong_lemmas.json \
  --out resources/audio
```
gTTS: `lang=el` (греч.), `lang=iw` (иврит).

## UI
Панель «Произнести» показывает подпись из sidecar/леммы (`wordStudyAudioCaption`).
