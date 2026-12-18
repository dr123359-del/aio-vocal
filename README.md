# AIO Vocal – auto mix & master wokalu dla FL Studio

Plugin VST3 typu „wszystko w jednym”. Wrzucasz go na ścieżkę miksera z wokalem, klikasz **AUTO**
i puszczasz wokal. Plugin słucha ok. 12 s śpiewu, analizuje nagranie i **sam ustawia cały łańcuch**:

| Etap | Co robi | Jak AUTO dobiera ustawienia |
|---|---|---|
| Wejście | gain staging | sprowadza średni poziom wokalu do ok. -20 dBFS |
| Low Cut | filtr 24 dB/okt | wyżej, gdy wykryje dudnienie poniżej 80 Hz |
| Bramka | wycina szum między frazami | włącza się tylko wtedy, gdy szum tła jest mniej niż 40 dB pod wokalem |
| EQ korekcyjny | błoto 300 Hz, „pudło” 800 Hz, ostrość 3,5 kHz | tnie tylko pasma, które wystają ponad wzorcowy wokal |
| Kompresor | wyrównanie dynamiki | ratio z rozpiętości dynamiki nagrania, próg i makeup ze stylu |
| De-esser | dzielenie pasma, tłumi tylko górę na S/Sz/Cz | próg i siła z poziomu sybilantów |
| Barwa | saturacja, dół 150 Hz, obecność 5 kHz, powietrze 12 kHz | dodaje jasność, gdy wokal jest matowy |
| Charakter | przester, dubler stereo, filtr lo-fi | z presetu |
| Przestrzeń | delay zsynchronizowany z BPM z FL i pogłos | zależnie od stylu |
| Wyjście | limiter szczytowy | sufit -1 dB |

Style: **Rap / Trap, Pop, R&B / Soul, Rock, Drill, Mowa / Podcast**.

Presety w klimacie artystów: **che (rage), Bleood Slayr (rage/jerk), mattproxy (hyperpop), disoc8 (dark),
rebzyyx (glitch), Lucy Bedroque (bedroom)**. To interpretacja brzmienia tej sceny, a nie oryginalne
ustawienia artystów.

Wybranie presetu z listy od razu ustawia gałki. Kliknięcie AUTO dopasowuje preset do Twojego głosu.

Sekcja **CHARAKTER**: przester (rage), szerokość / dubler stereo i lo-fi / telefon.
Przycisk **A/B** pozwala porównać wynik z oryginałem. Każdą gałkę możesz potem dalej kręcić ręcznie.
Raport w pluginie mówi, co wykrył i dlaczego to ustawił.

![AIO Vocal](docs/screenshot.png)

## Instalacja (Windows)
1. Pobierz `AIO-Vocal-Windows-VST3` z zakładki **Actions** tego repozytorium (ostatni zielony build, sekcja *Artifacts*) i rozpakuj.
2. Skopiuj folder `AIO Vocal.vst3` do `C:\Program Files\Common Files\VST3\`.
3. W FL Studio: **Options → Manage plugins → Find installed plugins**.
4. Na ścieżce miksera z wokalem: slot → **AIO Vocal**.

## Jak używać
1. Wybierz styl.
2. Kliknij **AUTO** i puść utwór (Play). Pasek pokazuje postęp, a po ok. 12 s śpiewu plugin sam kończy
   analizę. Możesz też kliknąć **STOP / ZASTOSUJ** wcześniej.
3. Gotowe. Jeśli chcesz, dopracuj gałki ręcznie.

Wskazówki:
- AIO Vocal ustaw jako **pierwszy** plugin na ścieżce wokalu. Jeśli używasz strojenia (Pitcher, NewTone,
  Auto-Tune), wstaw je **przed** AIO Vocal.
- Analizuj suchy wokal, bez innych efektów.
- Plugin robi mix i „master” wokalu. Na masterze całego bitu dalej przydaje się limiter
  (np. Fruity Limiter, Maximus).

## Budowanie samemu
```
cmake -B build
cmake --build build --config Release
```
JUCE pobiera się automatycznie. Test offline: `cmake -B build -DAIO_BUILD_TESTS=ON`, a potem uruchom `AIOVocalTest`.

Licencja JUCE: AGPLv3 / komercyjna (do użytku prywatnego wystarczy darmowa).
