Полная озвучка Strong (греч. + ивр.): 14196 слов.

Архив разбит на части (каждая проверена gzip/tar):
  resources/audio_parts/stronex-audio-part00.tar.gz … part17.tar.gz

Распаковка всех частей:
  mkdir -p ~/.local/share/bibleapp
  for f in resources/audio_parts/stronex-audio-part*.tar.gz; do
    tar -xzf "$f" -C ~/.local/share/bibleapp/
  done
  # или:
  # sudo mkdir -p /usr/share/bibleapp
  # for f in resources/audio_parts/stronex-audio-part*.tar.gz; do
  #   sudo tar -xzf "$f" -C /usr/share/bibleapp/
  # done

Появится каталог audio/ с G*.mp3, H*.mp3 и sidecar .txt
(первая строка .txt = произнесённая лемма).

Старый повреждённый stronex-audio-full.tar.xz удалён.
