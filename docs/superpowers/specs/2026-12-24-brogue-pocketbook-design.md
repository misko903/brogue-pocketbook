# Brogue pre PocketBook – návrh

Dátum: 2026-12-24 · Stav: schválené · Pracovný názov repa: `brogue-pocketbook`

## Prečo

PocketBook má logické hry aj textovky, ale poriadny roguelike sme preň nenašli.
Brogue CE je ťahová hra, takže pomalý e-ink jej neprekáža. Port má slúžiť aj
ostatným majiteľom PocketBookov, preto pôjde von ako open source (misko903).

## Ciele (prvá verzia)

- Samostatná natívna aplikácia v menu aplikácií, bez KOReadera (misko903).
- Celá hra Brogue CE s nezmenenými pravidlami.
- Ovládanie dotykom a bočnými tlačidlami, na výšku, čitateľné na 6" displeji.
- Rozohraná hra sa po zatvorení a znovuotvorení načíta tam, kde skončila.
- Testované na Verse Pro (PB634). Rozloženie sa počíta z rozmerov displeja, aby
  fungovalo aj na ďalších PocketBookoch s firmvérom 6.x.

## Mimo prvej verzie

- Slovenský preklad hry. Texty sú priamo v zdrojovom kóde, hra ostane po anglicky.
- Grafické dlaždice, farba na farebných modeloch, zvuk.
- Prehrávanie záznamov hier a varianty Rapid/Bullet Brogue.
- Samoaktualizácia (dá sa neskôr prevziať z Knihovníčka).
- Firmvér 5.x, Kobo a Kindle.

## Čo by bol neúspech, aj keby to „fungovalo“

- Po ťuknutí sa dlho nič nedeje a nevidno prečo.
- Hráč nerozozná stenu, dvere, príšeru a predmet.
- Rozohraná hra sa stratí po zatvorení aplikácie alebo vybití batérie.

## Spôsoby, ktoré sme zvažovali

| Spôsob | Výhody a nevýhody | Rozhodnutie |
| --- | --- | --- |
| **A) Natívna aplikácia (C/C++, InkView)** | spúšťa sa priamo z menu, základ je hotový v Knihovníčku; beží len na PocketBooku | **vybrané** (misko903) |
| B) Plugin do KOReadera | aj Kobo, Kindle, reMarkable; treba KOReader a prepojenie C s Lua | zamietnuté |
| C) Pôvodná obrazovka 100 × 34 bez úprav | najmenej práce; znak široký asi 1,2 mm | zamietnuté |

## Čo prevezmeme z Knihovníčka

- CMake a toolchain `SDK-B288`, SDK vetva `6.5`, GitHub Actions vrátane opravy `libtinfo5`.
- Spúšťací skript s `GLIBC_TUNABLES=glibc.rtld.execstack=2`, bez ktorého sa
  aplikácia na firmvéri 6.11+ nespustí. Časť o aktualizácii sa vynechá.
- Inštaláciu zo zipu do koreňa čítačky, zápis do logu a obsluhu
  ťuknutia, podržania a tlačidiel.

## Obrazovka a ovládanie (moje rozhodnutia)

```
+-----------------------------+
| You see a goblin.           |  správy, zalomené na šírku
+-----------------------------+
| ########.....               |
| #......+.....g              |  výrez mapy okolo postavy,
| #..@...######               |  asi 27 x 19 políčok
| #......#                    |
+-----------------------------+
| HP 34/40  Str 12  Depth 3   |  stav a najbližšia príšera
+-----------------------------+
| Explore | Rest | Search     |
| Pack    | Map  | Menu       |
+-----------------------------+
```

- **Ťuknutie na mapu:** postava tam dôjde, na susednú príšeru zaútočí.
- **Podržanie:** popis toho, čo na políčku je.
- **Bočné tlačidlá:** prepínajú výrez a celú mapu poschodia.
- **Okná hry** (batoh, otázky, menu) sa zväčšia na šírku displeja. Hra ich kreslí
  do tej istej mriežky ako mapu, preto treba do jej kreslenia doplniť malé
  hlásenie, kde okno je. Bez neho by ich výrez orezal.
- **Písanie textu** (názov predmetu, číslo podzemia): systémová klávesnica.
- **Vzhľad:** svetlé pozadie a tmavé znaky, teda opak pôvodnej hry. Farby sa
  prevedú na niekoľko odtieňov sivej a svetelné efekty sa vypnú.

## Ako to bude postavené

- `engine/`: Brogue CE ako git submodul na pevnej verzii. Zásahy do hry budú ako
  malé patche v `patches/`, aby sa dala ľahko preberať nová verzia.
- `src/platform/`: napojenie hry na čítačku. Hra beží vo vlastnom vlákne, InkView
  v hlavnom. Kreslí len hlavné vlákno; dotyky idú hre cez front udalostí.
- `src/core/`: výrez mapy, prepočet dotyku na políčko, zalomenie správ a prevod
  farieb. Bez InkView, testuje sa na PC.
- **Prekresľovanie:** displej sa obnoví, až keď hra čaká na ďalší ťah, a len tam,
  kde sa niečo zmenilo. Medzikroky a animácie sa preskočia. Pri zmene poschodia a
  po určitom počte ťahov sa obnoví celý displej kvôli duchom.
- **Súbory:** program v `/mnt/ext1/applications/brogue/`, uložené hry a rebríček v
  `/mnt/ext1/system/brogue/`.

## Ukladanie

Brogue neukladá stav, ale záznam všetkých ťahov, a pri načítaní ich celé prehrá.
Dlhá hra sa preto môže načítavať citeľne dlho. Priebeh ukáže ukazovateľ hry.

- Pri zatvorení aplikácie sa hra uloží sama.
- Záznam sa priebežne zapisuje aj počas hry, aby vybitie batérie nezničilo všetko.
- Ak bude načítanie na čítačke príliš pomalé, je to vec na nové rozhodnutie
  (napr. aplikáciu nezatvárať, len uspať čítačku), nie na tiché obídenie.

## Licencia

- Brogue CE je pod AGPL-3.0, celý port teda tiež. Zdrojový kód bude verejný a každé
  vydanie odkáže na presnú verziu.
- Časti prevzaté z Knihovníčka (GPL-3.0, autor misko903) sa s AGPL-3.0 dajú spojiť.
- V README bude, že ide o neoficiálny port, s poďakovaním autorom Brogue a Brogue CE.
- README po anglicky a slovensky.

## Testovanie

- Na PC: testy `src/core` a krátka hra s pevným číslom podzemia bez displeja.
- Na čítačke: ručne misko903, z buildu v GitHub Actions a s logom.

## Prvý míľnik: sonda

Ešte pred celým rozhraním jedno poschodie s výrezom mapy a chôdzou ťuknutím.
Zmeria a zapíše do logu:

1. čas od ťuknutia po prekreslenie (cieľ: do 1 sekundy),
2. čas načítania dlhého záznamu hry,
3. a ukáže, či sú znaky a odtiene na displeji čitateľné.

Ak sonda neprejde, zmení sa rozloženie alebo hra skôr, než sa postaví zvyšok.

## Na rozhodnutie staviteľovi

- Presná veľkosť políčka, písmo a počet odtieňov sivej (podľa sondy).
- Po koľkých ťahoch obnoviť celý displej.
- Ako často zapisovať záznam hry na disk.
