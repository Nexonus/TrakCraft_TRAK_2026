# TrakCraft

Voxelowa gra typu sandbox inspirowana Minecraftem, realizowana w ramach projektu z przedmiotu TRAK (semestr zimowy 2026) na Politechnice Warszawskiej.

## Sterowanie
 
| Klawisz / przycisk | Działanie |
|---|---|
| W / A / S / D | Ruch |
| Spacja | Skok (w trybie lotu: w górę) |
| Lewy Shift | W dół (w trybie lotu) |
| Ctrl | Sprint |
| Mysz | Rozglądanie się |
| Lewy przycisk myszy | Zniszczenie bloku |
| Prawy przycisk myszy | Postawienie bloku wybranego na pasku |
| 1–9 / kółko myszy | Wybór slotu na pasku bloków |
| T | Otwarcie czatu |
| F3 | Nakładka debugowa |
| Esc | Zamknięcie czatu / wyjście z gry |

Pasek na dole ekranu pokazuje wybrany blok i jego teksturę. Sloty 1–5 zawierają kamień, ziemię, trawę, muł (Silt) i blok warstwy spodniej (Mantle). Sloty 6–9 są puste.

## Komendy czatu
 
| Komenda | Działanie |
|---|---|
| `/fly` | Włącza lub wyłącza latanie |
| `/noclip` | Włącza lub wyłącza noclip; włączenie go włącza też latanie |
| `/frustum` | Włącza lub wyłącza frustum culling (do porównania) |
| `/freeze` | Zamraża lub odmraża bryłę widzenia używaną przez frustum culling |
| `/help` | Wyświetla listę komend |

## Opcje wiersza poleceń
 
| Opcja | Znaczenie |
|---|---|
| `-h`, `--help` | Wyświetla pomoc i kończy działanie programu |
| `--preset <nazwa>` | Preset terenu: `default`, `mountains`, `plains`, `lakes`, `seaside`, `badlands` |
| `--seeds <lista>` | Seedy do eksportu, na przykład `1,4,33-97`. Przy starcie gry pierwszy z nich staje się seedem świata (domyślnie 1337) |
| `--export` | Eksportuje dane terenu zamiast uruchamiać grę |
| `--dir <ścieżka>` | Folder docelowy eksportu (domyślnie `exports`) |
| `--area <n>` | Długość boku eksportowanego kwadratu w chunkach (domyślnie 8) |
| `--vertex-pulling` | Rysuje ściany chunków z rekordów odczytywanych przez shader wierzchołków |

### Porównanie trybów renderowania

Tryb klasyczny jest domyślny. Uruchom poniższe polecenia w PowerShellu z katalogu zawierającego program. Oba używają tego samego presetu i seeda.

```powershell
.\TrakCraft.exe --preset default --seeds 1337
.\TrakCraft.exe --preset default --seeds 1337 --vertex-pulling
```

W obu uruchomieniach poczekaj na załadowanie chunków. Przy tej samej pozycji i orientacji kamery oraz tym samym ustawieniu `/frustum` porównaj obraz i liczniki ścian, trójkątów oraz chunków pod `F3`. Sprawdź również stawianie i niszczenie bloków na granicy chunków.

Tryb vertex pullingu przechowuje 8 bajtów na odsłoniętą ścianę w buforze teksturowym OpenGL 3.3. Domyślna siatka przechowuje 120 bajtów na ścianę w buforach wierzchołków i indeksów. Oba tryby rysują po dwa trójkąty na ścianę.

#### Wyniki benchmarku

Pomiar wykonano w 1920 × 1080 na NVIDIA GeForce RTX 5080 Laptop GPU przez WSLg (Mesa/D3D12, OpenGL 3.3), z presetem `default`, seedem `1337` i zasięgiem 20 chunków. Kamera była nieruchoma, a scena renderowała się poza ekranem z wyłączonym VSync. Oba tryby rysowały 348 259 ścian. Tabela obejmuje dwie kompletne pary pomiarów.

| Pomiar | Tryb klasyczny | Vertex pulling |
| --- | ---: | ---: |
| Średni czas klatki renderera | 4,54 ms | 5,27 ms |
| FPS renderera obliczony ze średniego czasu klatki | 220 | 190 |
| Średni czas renderowania GPU | 2,73 ms | 4,25 ms |
| Średni czas przebudowy dwóch chunków po edycji bloku na ich granicy | 0,99 ms | 0,71 ms |

Przebudowę siatki mierzono osobno po edycji bloku na granicy chunków. Vertex pulling skrócił ją średnio o 28%. Czas klatki różnił się między próbami. W jednej parze vertex pulling skrócił go o 24%, a w drugiej wydłużył o 62%.

## Stan projektu (grudzień 2026)

Projekt jest w fazie grywalnego prototypu. Zaimplementowane zostało proceduralne generowanie nieskończonego świata który doładowuje się wokół gracza w chunkach 16x256x16. Świat renderowwany jest z atlasem tekstur, ambient occlusion oraz pomijaniem zasłoniętych ściań. Do możliwości przedstawianych graczowi zaliczyć możemy chodzenie, latanie czy niszczenie oraz stawianie bloków. 

## Opis realizacji wymagań projektowych


### 1. Proceduralne generowanie terenu
> Proceduralne generowanie terenu na podstawie mapy wysokości, np. z wykorzystaniem funkcji szumu, oraz co najmniej trzy rodzaje bloków o różnych teksturach

Teren generowany jest w wykorzystaniem obiektu `TerrainGenerator` znajdującym się w pliku `src/terrain.h`. Do tego celu wykorzystana została biblioteka szumu `FastNoise2`.

Mapa wysokości została zrealizowana w taki sposób, że dla każdej kolumny bloków (x, z) liczone są dwuwymiarowe pola szumów continentalness, erosion oraz weirdness. Splajny `hSpline`, `kSpline` oraz `pvSpline` zamieniają je na wysokość bazową terenu (`offset`), siłę szumu 3D (`k`) oraz szczyty i doliny.

Kształt 3D realizowany jest poprzez nakładanie na mapę wysokości trójwymiarowego szumu. Blok jest pełny gdy gęstość opisana wzorem `(offset - y) * k + szum * shapeStrength` jest dodatnia. Dzięki temu teren może mieć nawisy oraz strome ściany a nie tylko gładkie zbocza.

Generator używa czterech typów z obiektu `BlockType` znajdującego się w pliku `src/block.h`, mianowicie trawy, ziemi, kamienia i warstwy mantle na y = 0. Typ bloku zależy od głębokości pod powierzchnią (`blockFor`): na wierzchu znajduje się trawa, pod nią 3 bloki ziemi a poniżej kamień.

Każdy typ tekstury posiada własne kafelki atlasu, przypisane do ścian w tabeli `BlockInfo` znajdującej się w pliku `src/block.h`. Trawa ma osobne tekstury góry, boków oraz spodu.

Dodatkowo zrealizowane zostały również górskie grzbiety, kaniony z zawijaniem domeny, erozjami oraz opcjonalne mesy, tarasy, lejki krasowe i filary skalne. Zaimplementowane zostało 6 presetów terenu w pliku `src/terrain_config.h`, a generowanie jest deterministyczne dzięki czemu wpisując ten sam seed zawsze dostaniemy ten sam świat.


### 2. Podział świata na fragmenty (chunks)

> Podział świata na fragmenty (chunks) i tworzenie osobnej siatki geometrycznej dla każdego fragmentu

Chunk zdefiniowany został w pliku `src/chunk.h` i składa się z 16x256x16 bloków w `std::vector<BlockType>`, po 1 bajcie na blok. 

Obiekt `World` znajdujący się w pliku `src/world.h` trzyma chunki w `std::unordered_map<int64_t`, `std::unique_ptr<Chunk>>`, a kluczem są spakowane współrzędne chunka (cx, cz).

Każdy chunk posiada własne VAO, VBO oraz EBO. `Chunk::buildMesh()` buduje siatkę na CPU i wysyła ją na GPU przez `glBufferDat`a. `Chunk::draw()` rysuje cały chunk jednym wywołaniem `glDrawElements`, z macierzą modelu przesuwającą go na miejsce w świecie.

Każda ściana to 4 wierzchołki oraz 6 indeksów. Wierzchołek zawiera pozycję (3 floaty), współrzędne UV (2) i jasność (1).


### 3. Pomijanie ścian bloków zasłoniętych przez sąsiednie bloki

> Pomijanie ścian bloków zasłoniętych przez sąsiednie bloki, również na granicach fragmentów świata

Dla każdego pełnego bloku w `Chunk::buildMesh()` sprawdzanych jest 6 kierunków z tablicy `FACES` znajdującej się w pliku `src/block_faces.h`. Ściana trafia do siatki tylko wtedy, gdy blok obok w jej kierunku nie jest pełny (`blockInfo(...).solid`)

Granice chunków wyznaczane są dzięki temu, że sąsiedni blok odczytuje `Chunk::sample()`. Gdy współrzędna wychodzi poza chunk, funkcja pyta sąsiedni chunk przez wskaźniki `neighbor[0..3]`. `World::create()` ustawia je w obie strony przy tworzeniu każdego chunka.

`World::update()` buduje siatkę chunka dopiero wtedy, gdy istnieją wszyscy czterej sąsiedzi, więc ściany na granicy nigdy nie są generowane na zapas.

Dodatkowo włączony został backface culling GPU (`glEnable(GL_CULL_FACE)`). Narożniki ścian w `FACES` są ułożone przeciwnie do ruchu wskazówek zegara, patrząc z zewnątrz bloku.


### 4. Teksturowanie bloków oraz proste oświetlenie
> Teksturowanie bloków oraz proste oświetlenie umożliwiające rozróżnienie orientacji ich ścian

Atlas tekstur znajdujący się w pliku `assets/atlas.png` ma 256x256 pikseli i kafelki 16x16 pikseli, przygotowane w Aseprite. Wczytywany jest przez `src/texture.h` z filtrowaniem `GL_NEAREST`, żeby piksele pozostały ostre.

`Chunk::buildMesh()` wylicza współrzędne UV kafelka z numeru zapisanego w `BlockInfo::tiles` dla danej ściany. Ustawiony margines wynoszący 0.0005 zapobiega przenikaniu sąsiednich kafelków na krawędziach.

Każda ściana ma stałą jasność zależną od kierunku (`FACES[i].shade`):
- góra 1.0
- ściany +-Z 0.9
- ściany +-X 0.8
- spód 0.5

Dzięki takiemu zabiegowi orientację ściany widać nawet przy tej samej teksturze. Zostało to na razie wprowadzone jako opcja tymczasowa mająca na celu pokazania działania ambient occlusion.

Jasność ściany jest mnożona przez współczynnik ambient occlusion i zapisywana w wierzchołku. Fragment shader (`shaders/first.frag`) mnoży przez nią kolor tekstury.


### 5. Kamera umożliwiająca swobodne poruszanie się po scenie oraz dodawanie i usuwanie bloków wskazanych przez użytkownika

> Kamera umożliwiająca swobodne poruszanie się po scenie oraz dodawanie i usuwanie bloków wskazanych przez użytkownika

Kamera pierwszoosobowa (`src/camera.h`) obraca się myszą. Ruchem steruje `Player` (`src/player.h`) realizując takie funkcjonalności jak chodzenie z przyspieszeniem i tarciem, sprint, skok, grawitacja czy kolizje z blokami. Fizyka działa ze stałym krokiem 60 Hz (`FIXED_DT` w `main.cpp`).

Swobodny ruch po scenie zapewniają komendy czatu: `/fly` włącza latanie z kolizjami, a `/noclip` latanie przez bloki.

Wskazywanie bloku realizowane jest przez `raycastBlocks()` znajdujące się w pliku `src/raycast.h` prowadzi promień od kamery w kierunku patrzenia algorytmem DDA (Amanatides & Woo), blok po bloku, maksymalnie na 6 bloków. Zwraca trafiony blok i ścianę, w którą uderzył promień.

Lewy przycisk myszy usuwa trafiony blok (`World::setBlock(..., Air)`). Prawy przycisk stawia kamień po stronie trafionej ściany, o ile nie nachodzi on na gracza (`blockOverlapsPlayer`). Każde wciśnięcie działa raz, a przy otwartym czacie kliknięcia są ignorowane. 

Na razie brakuje jeszcze celownika, wskazywany jest blok na środku ekranu ale nie jest on w żaden sposób jeszcze oznaczany.


### 6. Aktualizacja siatek wyłącznie fragmentów, których geometria zmieniła się wskutek edycji, z uwzględnieniem sąsiednich fragmentów

> Aktualizacja siatek wyłącznie fragmentów, których geometria zmieniła się wskutek edycji, z uwzględnieniem sąsiednich fragmentów

`World::setBlock()` zmienia blok i oznacza jego chunk flagą `dirty`

Jeżeli blok leży na granicy chunka (lokalne x albo z równe 0 lub 15), oznaczany jest też sąsiedni chunk po jego stronie, ponieważ jego ściana graniczna mogła się właśnie odsłonić albo zakryć.

`World::update()` przebudowuje tylko oznaczone chunki (najwyżej 4 na klatkę), wywołując `Chunk::buildMesh()`. Pozostałe siatki zostaja na GPU bez zmian.


### 7. Odrzucanie fragmentów znajdujących się poza bryłą widzenia kamery 

> Odrzucanie fragmentów znajdujących się poza bryłą widzenia kamery (frustum culling)

Frustum (`src/frustum.h`) przechowuje 6 płaszczyzn bryły widzenia kamery - lewą, prawą, dolną, górną, bliską i daleką. `main.cpp` w każdej klatce wyznacza je od nowa z macierzy `projection * view` metodą Gribba-Hartmana: każda płaszczyzna to suma lub różnica dwóch wierszy tej macierzy.

Przed narysowaniem chunka `World::draw()` sprawdza jego prostopadłościan:

- **x** od `coord.x * 16` do +16
- **y** od 0 do 256
- **z** od `coord.y * 16` do +16

Jest to miejsce, w którym macierz modelu `Chunk::draw()` umieszcza siatkę.

Przeprowadzany jest test (`Frustum::isBoxVisible`): dla każdej płaszczyzny brany jest ten narożnik prostopadłościanu, który leży najdalej w stronę wnętrza bryły. Jeśli nawet jest on po zewnętrznej stronie którejkolwiek płaszczyzny, chunk leży w całości poza bryłą i jest pomijany. Test nigdy nie odrzuca widocznego chunka, a przy krawędziach bryły może zostawić kilka niewidocznych.

Liczba rysowanych chunków trafia do nakładki pojawiającej się po kliknięciu przycisku F3.

Komenda `/frustum` wyłącza i włącza culling, żeby porównać oba warianty. Komenda `/freeze` zamraża bryłę widzenia i można wtedy odlecieć kamerią i zobaczyć z zewnątrz które chunki są rysowane. 

### 8. Prezentacja statystyk

> Prezentacja statystyk: czas renderowania klatki, liczba widocznych fragmentów i liczba renderowanych trójkątów. Należy porównać wariant generujący wszystkie ściany bloków z wariantem pomijającym ściany zasłonięte dla tej samej sceny i kamery.

W aktualnym stanie projektu zrealizowana została na razie nakładka pojawiająca się po wciśnięciu klawisza F3 (`src/debug.h`, Dear ImGui). Pokazuje ona FPS, TPS i pozycję gracza. Pokazuje też liczbę rysowanych chunków, czyli widocznych po frustum cullingu, na tle wszystkich chunków z siatką oraz liczbę renderowanych trójkątów, ścian i wierzchołków. 

## Przykładowe zrealizowane rozszerzenia

> Przykładowe rozszerzenia: łączenie sąsiadujących ścian w większe prostokąty (greedy meshing), uproszczone voxelowe ambient occlusion, przezroczysta woda lub doczytywanie fragmentów podczas ruchu kamery. Rekomendowana jest implementacja w C++ z wykorzystaniem OpenGL lub w JavaScript z wykorzystaniem WebGL. Gotowe biblioteki szumu i obsługi interfejsu są dopuszczalne; generowanie siatek i odrzucanie niewidocznej geometrii należy zaimplementować samodzielnie.

### Voxelowe ambient occlusion

`Chunk::buildMesh()` sprawdza dla każdego wierzchołka ściany trzy przylegające do niego bloki: dwa boczne i narożny. Wynikiem jest jeden z 4 poziomów zacienienia, przeliczany na jasność z tabeli `AO_BRIGHTNESS` {0.45; 0.65; 0.82; 1.0}.

Gdy oba bloki boczne są pełne, wierzchołek dostaje najciemniejszy poziom niezależnie od narożnika.

Czworokąt jest dzielony na trójkąty wzdłuż tej przekątnej, która lepiej pasuje do rozkładu zacienienia (porównanie sum AO w przeciwległych narożnikach). To usuwa typowe artefakty ambient occlusion.

### Doczytywanie chunków podczas ruchu

`World::update()` zleca generowanie brakujących chunków na dwóch wątkach roboczych. Kolejka przyznaje pierwszeństwo chunkom najbliżej gracza i zmienia priorytety po jego przejściu do innego chunka. Gotowe dane spoza aktualnego obszaru ładowania są odrzucane.

Wątek renderujący przyjmuje do czterech wygenerowanych chunków na klatkę i sprawdza budżet 1 ms przed przyjęciem każdego z nich. Budowa siatek i przesyłanie ich do OpenGL odbywają się na tym samym wątku, z limitem czterech siatek na klatkę, łącznie z przebudowami. Przy starcie gra czeka na dane dziewięciu chunków wokół miejsca pojawienia się gracza, zanim uruchomi fizykę.

Chunki dalsze niż zasięg + 2 są usuwane z pamięci, a ich sąsiedzi tracą do nich wskaźniki.

Zasięg ustawia stała `RENDER_CHUNKS` w `main.cpp`.

#### Benchmark lotu

Porównano wersję `82ebe91` z wersją generującą teren w dwóch wątkach. Kamera w obu wersjach miała identyczną pozycję w każdej klatce na trasie około 600 bloków. Oba przejazdy zaczynały się z załadowanym terenem wokół kamery. Użyto klasycznego renderera, presetu `default`, seeda `1337` i zasięgu 20 chunków.

Pomiar wykonano w 1920 × 1080 na NVIDIA GeForce RTX 5080 Laptop GPU przez WSLg (Mesa/D3D12, OpenGL 3.3). Scenę renderowano poza ekranem z wyłączonym VSync i synchronizacją GPU po każdej klatce. Wyniki obejmują dwie pełne pary po 720 klatek na wersję w każdej parze. Trzeci przebieg w WSLg przekroczył limit czasu.

| Pomiar | Przed zmianą | Generowanie w tle |
| --- | ---: | ---: |
| Średni FPS renderera | 38,5 | 102,7 |
| p95 czasu klatki | 52,86 ms | 13,33 ms |
| p99 czasu klatki | 62,03 ms | 17,11 ms |
| Średni czas `World::update()` | 15,60 ms | 2,46 ms |

Po zmianie średni czas aktualizacji świata spadł o 84%, a liczba rysowanych ścian wzrosła średnio o 0,32%.

## Potencjalne dalsze usprawnienia:

* Implementacja przezroczystej wody
* Dokończenie implementacji jaskiń
* Zapisywanie oraz wczytywanie zmian w świecie
* Mgła na granicy zasięgu renderowania i mipmapy tekstur
* Okrągły zasięg renderowania oraz budowanie siatek chunków w osobnym wątku
