# Pi4000 – plán vývoje externích pluginů

**Stav vývoje** – M1 byl vyzkoušen na Pi 4, M2 má první
[testy kompatibility na počítači](COMPATIBILITY.md) a
[pracovní nástroj SDK](../../plugin-sdk/README.md). Výchozí stav je Pi4000 2.08,
`simplemusic-repo/Pi4000` na commitu `61cb092`. Na Pi 4 byly spuštěny
dva externí moduly v jednorázovém sestavení. [Měření M1](M1.md)
popisuje omezení a dosud neověřené scénáře. Správce balíčků, veřejné
SDK a aktualizační kanál zatím nejsou součástí běžného sestavení.

**Cíl:** uživatel přidá podporu nového zařízení zkopírováním balíčku na
datový oddíl SD karty. Vývojáři stačí veřejné SDK, příklady a testovací
prostředí. Pokud zařízení využívá již podporované rozhraní, jeho přidání
nesmí vyžadovat úpravu ani nové sestavení jádra.

**Další krok M2** – nad vyzkoušenou kontrolou balíčku připravte čtení
více složek přes stávající FAT rozhraní. Ověřte nouzové vypnutí před
prvním načtením, kolize ID, neúplné čtení a souběh vadného a platného
balíčku. Oddělte hledání od spuštění a čtení rozložte mezi průchody
servisní smyčkou. Zachovejte omezený profil Wasm z [M1](M1.md).
Přímé nasazení z Macu nyní pokrývá vývojové aktualizace. Vlastní
kanál OTA v M4 je odložený a není podmínkou M2 ani M3.

## 1. Pravidla pro malé a převzatelné změny

1. Vycházejte z čistého `upstream/main`. U každé etapy uveďte výchozí
   commit, rozsah, měření, omezení a postup vypnutí nebo odebrání změny.
2. Nový kód soustřeďte do `machine/arm/plugins/`, veřejnou část do
   `plugin-sdk/`, dokumentaci do `docs/plugins/`. Používejte styl,
   sestavovací postup a licenční pravidla původního projektu.
3. V původním kódu ponechte pouze nezbytné volání adaptéru nebo předání
   již existujícího údaje. Před novým voláním prověřte, zda údaj nelze
   získat ze stávajícího rozhraní. Nepřidávejte rozsáhlé podmínky,
   plošné změny formátování, kopie ovladačů ani nesouvisející opravy.
4. Plugin nesmí odkazovat na soukromé symboly, adresy registrů nebo
   vnitřní struktury emulátoru. Jádro nesmí znát značku příslušenství,
   jeho adresu, protokol, teplotní křivku ani grafiku.
5. Udržujte sestavení bez pluginů. V sestavení se správou pluginů a bez
   balíčků nesmí přibýt položka F11, rezervace pinů, síťový provoz ani
   pravidelné dotazování periferií. Změřte i cenu prázdného průchodu.
6. Zpracování událostí nesmí blokovat CPU Amigy, zvuk, obraz ani obsluhu
   úložiště. Do časově citlivých cest nevkládejte volání cizího kódu,
   alokace, čekání na zámek, textové logování ani síťové operace.
7. Jeden commit řeší jeden problém. Oddělte import závislosti, integraci,
   rozhraní, ovladače a úpravy forku. Historii sdílené větve nepřepisujte.
8. Pro každou změnu původního souboru evidujte důvod, zvažovanou cestu bez
   zásahu, vlastníka dat, náklady při nečinnosti a regresní test. Před PR
   odstraňte nepotřebné zásahy a prověřte celý rozdíl proti autorovu main.
9. Dodržujte [pravidla kompatibility](COMPATIBILITY.md). Po každém sloučení
   od autora ověřte nezměněné starší balíčky a původní oprávnění. Selhání
   vyřešte před předáním. Nepřepisujte vzorový balíček podle nového chování.

## 2. Větve, aktualizace a předání autorovi

| Větev | Účel |
|---|---|
| `upstream/main` | Referenční historie autora |
| `origin/main` | Čistá kopie autora aktualizovaná pouze rychlým posunem vpřed |
| `origin/plugins` | Dlouhodobá integrační větev, obecné API, SDK a testy |
| `feature/plugin-*` | Krátkodobé práce na jednotlivých etapách |
| `fix/*` | Samostatně převzatelné opravy původního Pi4000 |
| `plugin-edition` | Budoucí větev odvozená z plugins pro vlastní OTA a označení vydání |

Při synchronizaci načtěte oba vzdálené repozitáře a prověřte rozchod
historie. Pokud nelze main posunout pomocí `--ff-only`, zastavte synchronizaci
a zjistěte příčinu. Sloučení nového základu nejprve ověřte v dočasné větvi.
Přenášejte změny od autora přes `plugins` do `plugin-edition` vždy tímto
směrem. Po každém sloučení zopakujte sestavení, testy a kontrolu zásahů.
Změny OTA nikdy neslučujte zpět do obecné větve. Rozpracované funkce
z jiných větví forku nepřibírejte jako skryté závislosti.

Při přípravě PR vyjděte z aktuálního main autora a přeneste pouze příslušné
commity. Vynechte tento interní plán, [pravidla větve](README.md),
automatizaci forku `.github/workflows/plugin-compatibility.yml`, případný katalog,
značku edice, vlastní čísla verzí i adresu forku. Dokumentaci určenou autorovi
připravte v jazyce projektu. Ověřte sestavení z čistého klonu bez souborů
z pracovního adresáře. Podle [CONTRIBUTING.md](../../CONTRIBUTING.md)
autor žádá nejprve issue k větším změnám. Před předložením série s ním
projednejte rozsah a pořadí. Experiment ve forku neznamená souhlas autora.

### Kontrola před každým předáním

```sh
git fetch --no-tags upstream main
git status --short --branch
git log --oneline upstream/main..HEAD
git diff --stat upstream/main...HEAD
git diff --check upstream/main...HEAD
git diff upstream/main...HEAD -- machine/arm/bm_update.c scripts/make-update.sh VERSION
bash plugin-sdk/experimental/m1/test.sh
bash tools/tests/plugins/run.sh
```

Rozdíl v aktualizacích a souboru VERSION má být prázdný. Při kontrole
nezapomeňte na jiné změny autora od společného předka a na nové soubory.

## 3. Hranice mezi jádrem, správcem a pluginem

| Místo v současném projektu | Navržený rozsah integrace | Ověření |
|---|---|---|
| Sestavení jádra | Jedna volba a seznam zdrojů, prázdný adaptér při vypnutí | Obě varianty pro cíle 3, 4 a 500 |
| `machine/Emu68/src/aarch64/start.c` | Inicializace po zpřístupnění dat a omezená obsluha v servisní smyčce | Čas na jádře 2 a latence disků |
| `machine/arm/bm_fat.h` | Stávající čtení adresářů a souborů přes vlastníka úložiště | FAT32, exFAT, chybějící a poškozené soubory |
| `machine/arm/aga_hvs.c` | Jediný vstup F11 a vykreslení obecných ovládacích prvků | Bez balíčků beze změny, dlouhé texty a návrat |
| `machine/arm/bm_led.c`, `aga_glue.c` | Nejprve využít existující zdroje stavů bez závislosti na přidělení LED pinu | Funguje také bez fyzických LED |
| `machine/arm/bm_cfg.c`, `bm_sd.c`, `bm_xhci.c` | Oddělit začátek vypínání a prokázané dokončení zápisů | Selhání, restart, aktualizace a běžné vypnutí |

Tabulka vymezuje místa k prověření. Není nutné měnit každý uvedený soubor.
Správce vlastní životní cyklus, fronty, rozpočty a oprávnění. Adaptéry
zajišťují přístup k prostředkům jménem pluginu. Zařízení obsluhuje
samostatný balíček. Menu na jádře 3 čte konzistentní snímek dat a změny
předává frontou. Nespouští plugin ani nezapisuje na kartu během vykreslení.

## 4. Rozhodnutí o formátu a spouštění

První prototyp porovná malý interpret s omezením počtu instrukcí
(včetně možnosti WASM) a nativní modul pro AArch64 big-endian. U každé
varianty zaznamenejte velikost programu, RAM, čas načtení a obsluhy,
nároky na nástroje, licenci, možnosti ukončení chybného programu
a přenositelnost mezi deskami. Ověřte dostupnost potřebných funkcí
bez operačního systému, zarovnání a pořadí bajtů.

- U interpretu ověřte meze paměti, zákaz nedovolených importů, vyčerpání
  rozpočtu a instrukční smyčku. Omezte také dobu poskytovaných služeb.
- U nativního modulu ověřte relokace, vstupní bod, ABI a synchronizaci
  instrukční a datové cache. Nativní kód bez izolace může poškodit celý
  systém. Seznam oprávnění ani časovač jej bezpečně nezastaví. Takový
  prototyp používejte pouze s důvěryhodným kódem a označte omezení.
- Pro jednoduché vazby LED a tlačítek zvažte deklarativní profil nad
  stejnými službami. Nenahrazuje zkoušku načtení skutečného externího kódu.
- Pro první vydání vyberte jediný programovatelný formát. Rozhodnutí
  zapište včetně naměřených výsledků a důvodů odmítnutí ostatních variant.
  Nezavádějte tři samostatná běhová prostředí.

## 5. Balíčky, aktivace a zotavení

Nástroj pro M2 zpracovává dva soubory v jedné složce. Na datovém oddílu
je pro ně navrženo následující umístění.

```text
amiga/plugins/<id>/plugin.ini
amiga/plugins/<id>/plugin.wasm
```

Spustitelný příklad manifestu a postup zkoušky udržujte na jednom místě
v [návodu SDK](../../plugin-sdk/README.md). Před přidáním `settings.ini`
a `lang/<jazyk>.ini` vyřešte jejich kontrolu při schvalování balíčku.
Uživatelskou konfiguraci uchovávejte mimo balíček v
`amiga/dat/plugins/<id>/config.ini`, aby přežila jeho výměnu.

1. **Objevení:** před načtením kódu zkontrolujte délky, počet balíčků,
   velikosti, shodu ID s adresářem, kolize bez ohledu na velikost písmen,
   oddělovače cest, verze a dostupné funkce. Neprovádějte kód při skenování.
2. **Schválení:** nový plugin je vypnutý. Zobrazte původ, verzi a požadované
   prostředky. Schválení se vztahuje na konkrétní obsah a prostředky.
   Po změně balíčku či rozšíření oprávnění vyžádejte nové potvrzení.
3. **Detekce:** ověřte kompatibilitu desky a volné prostředky před detekcí.
   Neprovádějte plošné skenování sběrnic ani zkušební řídicí zápisy.
   Nedostupné zařízení skryjte z běžného menu, důvod ponechte v diagnostice.
4. **Spuštění:** rezervujte prostředky jako celek, inicializujte a přihlaste
   odběry. Při chybě vraťte i částečně přidělené prostředky do původního stavu.
5. **Provoz:** obsluhujte jen přihlášené události a časovače. Evidujte
   spotřebu času, maximum paměti, přetečení front a poslední chybu.
6. **Vypnutí:** zastavte nové požadavky, zrušte časovače a odběry, dokončete
   rozpracované operace a uvolněte piny. Pokud nelze zaručit bezpečné
   vyložení kódu, změnu proveďte po restartu a sdělte to v menu.
7. **Obnova:** ještě před načtením pluginů zkontrolujte nouzové vypnutí
   z karty, navržené jako `amiga/plugins/disabled.flag`. Musí fungovat
   i při pádu před otevřením F11. Ověřte odstranění vadného balíčku,
   návrat ke starší verzi a zachování konfigurace.

## 6. Modulární SDK a data z Amigy

Každá služba má identifikátor, vlastní verzi a dotaz na dostupnost.
Povinná chybějící funkce zabrání aktivaci s uvedením důvodu. Volitelná
funkce může chybět. Oddělte verzi firmware, API, balíčku a konfigurace.
U každého údaje určete jednotku, platnost, čas vzorku, vlastnictví paměti
a chování při resetu. Stav „není známo“ nesmí být zaměněn za nulu.

| Služba | První ověřitelný rozsah | Další samostatná rozšíření |
|---|---|---|
| Systém | Deska, verze, monotónní čas, časovač, log | Teplota, frekvence, stav sítě |
| Amiga | Napájení, filtr, souhrnná aktivita disků a motoru disket | DF0–DF3, médium, stopa, čtení a zápis, HDD a CD zvlášť |
| Události | Počáteční snímek, změny, reset, ukončení | Video, FPS, AGA/RTG, paměť, audio a vstupy |
| Hardware | GPIO výstup a rezervace | GPIO vstup, PWM, I²C, SPI, UART, USB podle desky |
| Síť | Samostatná volitelná služba UDP | TCP, řízené sdílení údajů mezi pluginy |
| Uživatelské rozhraní | F11, přepínač, číslo, výběr pinu, test | Podmenu, překlady, závislosti, diagnostika |
| Úložiště | Omezená konfigurace vlastního ID | Kvóty, export a obnova |
| Ovládání | V první etapě pouze čtení stavů Amigy | Samostatně povolené požadavky na pauzu, média, restart a vypnutí |

V základu 2.08 se `bm_hd_last_req` používá pro společnou indikaci disků
a CD. `frf_floppy_lit()` vyjadřuje běh motoru. Z těchto signálů nelze
odvodit konkrétní mechaniku, směr přenosu ani stopu. Stav filtru CIA
odebírejte před převodem na PWM. Podrobnější události přidávejte až
s ověřeným zdrojem dat a testem správnosti.

Fronty musí mít horní mez. Slučujte opakované indikace aktivity, krátké
impulzy zachyťte časem poslední aktivity nebo čítačem. Při ztrátě změn
vyžádejte nový snímek. Kritické přechody vypnutí nevoďte přes ztrátovou
frontu. Omezte počet obsloužených zpráv i čas na jeden průchod.

### Před stabilizací prvního API

Ještě před M3 ověřte v simulátoru tři rozdílné způsoby použití ze sekce 7.
Použijte stejnou správu balíčků, oprávnění a konfigurace. Nahraďte jen
zdroje dat a fyzické výstupy. Výsledek zaznamenejte před vyhlášením
kompatibility pro veřejné pluginy.

| Příklad | Co musí rozhraní unést |
|---|---|
| LED | Jednoduchá vazba signálu, volba volného pinu a polarita bez ručního psaní instrukcí Wasm |
| Displej | Výběr více údajů v menu, první snímek, krátký impulz, omezení četnosti a obnova po odpojení |
| Ventilátor | Stav mezi voláními, časovač, hystereze, chybějící čidlo, zamítnutá rezervace a chyba přenosu |

Ověřte vzájemné soužití a odebrání jednoho pluginu za provozu ostatních.
Vývojář musí vystačit s názvy služeb a typy ze SDK. Číslování bitů,
vnitřní struktury ani ruční úprava binárního souboru do běžného návodu
nepatří. Profil M2 zatím pokrývá jen část těchto scénářů. Pokud bude
nutné přidat stav nebo obecný přenos zpráv, změňte před vydáním profil
a jeho adaptér. Zachovejte společnou kontrolu balíčků a služeb.

## 7. Hardware a bezpečné vypínání

Správce prostředků musí znát i zařízení původního jádra. Prověřte
[GPIO joysticky](../GPIO_ATARI.md), [LED](../LEDS.md), sériový port,
přepínání funkcí pinů a rozdíly RP1 na Pi 5. Vyhraďte pin včetně režimu,
pro I²C rezervujte kombinaci sběrnice a adresy, pro SPI řadič a výběr
zařízení. Sdílenou sběrnici obsluhujte sériově s časovým limitem.
Odmítněte konflikt před změnou elektrického režimu a zobrazte vlastníka.
Ověřte kolizi pluginu s jádrem i dvěma dalšími pluginy a návrat po chybě.

### Samostatná oprava pořadí při PowerOFF

Ve výchozím commitu nastaví `bm_cfg.c` hodnotu `off_state = 2` před
`bm_log_flush()`. V `aga_hvs.c` to stačí pro zobrazení výzvy k odpojení.
Teprve poté volá `bm_pi_poweroff()` v `bm_sd.c` funkce `sd_last_flush()`
a `bm_usb_last_sync()`. Tyto funkce nevracejí potvrzení úspěchu.
Při čekání na zámek SD může funkce skončit před provedením synchronizace.

- Opravu připravte odděleně od podpory pluginů. Nejprve ověřte pořadí
  pomocí testu se zpožděním a chybou synchronizace. Změřte chování se
  zapnutým i vypnutým logem a se zápisy na SD i USB.
- Při požadavku na vypnutí zastavte nové zápisy a dejte pluginům omezenou
  možnost dokončit práci ještě před uzavřením logu a síťových služeb.
  Ověřte dokončení všech aktivních úložišť včetně chybových návratů.
- Až po úspěchu zobrazte výzvu k odpojení a povolte jednu předem schválenou
  akci řadiče napájení. Po tomto bodě už neprovádějte zápisy ani do logu.
  Při chybě nebo vypršení limitu nehlašte bezpečné odpojení, zobrazte
  důvod a zablokujte automatické odpojení napájení.
- Odlište vypnutí, restart, změnu konfigurace a aktualizaci. Ověřte, že
  k odpojení nedojde při restartu ani během OTA. Ovládání napájení
  nezpřístupňujte, dokud není tento postup ověřený na zařízení.

### Referenční pluginy

1. **Externí LED:** nejprve jeden výstup pro aktivitu disků, potom Power,
   motor disket, polarita a délka impulzu. Uživatel vybere volný pin
   a ověří jej tlačítkem v F11. Zachovejte původní vestavěné nastavení LED.
2. **Argon ONE:** začněte Pi 4 a V2. Nejprve otestujte řízení ventilátoru
   včetně hystereze, chybějící teploty a selhání komunikace. Adresa
   `0x1A` sama nedokazuje identitu zařízení. Tlačítko a odpojení napájení
   ověřujte zvlášť. Pi 5 a V3 vyžadují vlastní ověření protokolu a firmwaru.
   Pro zkoušky nepoužívejte produkční instalaci Home Assistantu.
3. **Waveshare:** jako příklad síťového odběratele posílejte pouze stav
   a změny. Vyzkoušejte obnovu po ztrátě paketů a odpojení displeje.
   Displej nesmí zpomalit emulaci. Příjem ovládacích příkazů zvenčí
   do tohoto příkladu nepatří.

## 8. Dokumentace pro uživatele, programátory a AI

S prvním použitelným API dodejte následující součásti `plugin-sdk/`:

- `README.md` a `QUICKSTART.md` s instalací, nabídkou F11, výměnou,
  zálohou, odinstalací, nouzovým startem a konkrétní zkouškou LED.
- `API_REFERENCE.md`, `EVENTS.md`, `HARDWARE.md` a `SETTINGS.md`
  s typy, příklady, jednotkami, limity, chybami a tabulkou desek.
  Uvádějte dostupnost podle skutečného sestavení a verze API.
- `AI_INSTRUCTIONS.md` s postupem od požadavku přes výběr služeb
  a šablony po sestavení, validaci balíčku a testy. Zakazujte odhadovat
  neexistující funkce. Při chybějící službě popište omezení a návrh
  rozšíření API bez přímého zásahu do vnitřních struktur.
- Šablonu, minimální příklad bez hardwaru, příklad externí LED a nástroje
  pro vytvoření projektu, sestavení, kontrolu balíčku a simulaci událostí.
  Testujte stejné příklady, které jsou zveřejněné v návodu.
- Připravte zkoušku s čistým SDK bez přístupu ke zdrojům jádra. Vývojář
  nebo AI vytvoří nový plugin se dvěma volitelnými piny podle návodu,
  sestaví jej, ověří kolizi pinů a spustí simulaci. Zaznamenejte každé
  místo, kde bylo nutné dohledat údaj mimo SDK, a návod doplňte.

## 9. Aktualizace testovací edice z vlastního GitHubu

Tato část patří pouze do `plugin-edition`. Zachovejte ruční otevření
F11 → System → Update a výslovné potvrzení instalace. Zdroj nastavujte
při sestavení edice na GitHub Releases repozitáře `CooLajz/Pi4000`.
Výchozí sestavení obecné větve musí používat původní zdroj autora.

- V `bm_update.c` ověřte výběr kanálu, tag, název a původ balíčku.
  Dosavadní parser přijímá dvě číselné části a přeskakuje prerelease.
  Před použitím označení typu `2.08-p3` zaveďte samostatné porovnání
  základní verze a revize edice. Otestujte p9 → p10, změnu základu,
  shodnou verzi, cizí tag, návrat, chybějící ZIP a prázdný seznam.
  Nikdy automaticky nenahrazujte chybějící vydání balíčkem jiného kanálu.
- Před prvním balíčkem zkontrolujte skutečně distribuované verze,
  `scripts/update-base/from.txt` a `scripts/make-update.sh`. Hodnota
  1.93 ve výchozím stromu popisuje základ autora. Podporované přechody
  edice určete podle jejích vlastních vydání. Zachovejte potřebné migrace,
  při nejistotě je neodstraňujte. Dočasné převody testovacích dat vytvářejte
  pouze na výslovnou žádost a odstraňte před veřejným vydáním.
- Zachovejte ověření SHA-256, kontrolu po zápisu, obnovu po výpadku
  a návrat k předchozí verzi. Ověřte čistou instalaci, přeskočení vydání,
  nekompatibilní konfiguraci bez přepsání, plnou kartu a poškozený ZIP.
  Aktualizace nesmí přepisovat uživatelské pluginy ani jejich data.
- První přechod na edici vyžaduje samostatnou instalaci. Předem ověřte
  aktivní `kernel=` v `config.txt`. Aktualizátor mění standardní obrazy,
  nikoli volbu jádra. Při nestandardním názvu může počítač dál spouštět
  staré jádro. Po restartu ověřte skutečnou verzi, kanál a konfiguraci.
- Případnou automatizaci omezte nejprve na sestavení, testy a přípravu
  návrhu vydání. Před distribucí ověřte zdroje, licence, obsah archivu
  a vyloučení soukromých dat. Aktualizace samotných pluginů a katalog
  představují samostatný budoucí návrh.

## 10. Etapy a podmínky dokončení

Stav měňte až po doložení výsledků. Pro každou etapu připojte odkaz
na commit, postup zkoušky, skutečný výsledek a zbývající rizika.

- [x] **M0 – základ.** Oddělená větev ze stejného základu jako autor,
  plán, pravidla a přehled integračních míst.
- [ ] **M1 – měření a volba technologie.** [První experiment](M1.md)
  a volba Wasm pro M2 jsou hotové. Úplné srovnání s originálem,
  prázdným správcem a zátěží zůstává otevřené do dostupnosti těchto variant.
- [ ] **M2 – minimální průchod na Pi 4.** Dva různé externí balíčky se
  stejným jádrem, ověření manifestu, časovač, log, aktivační přepínač,
  diagnostika a nouzový start. Bez přístupu k fyzickým pinům.
- [ ] **M3 – první veřejné rozhraní ve forku.** F11, uložení nastavení,
  odběry stavů, GPIO, simulátor a příklad LED vytvořený z čistého SDK.
  Změna pluginu nevyžaduje výměnu jádra. Ověřené konflikty a deaktivace.
- [ ] **M4 – dlouhodobá zkouška edice.** V odvozené větvi ověřený
  přechod mezi dvěma testovacími verzemi z vlastního GitHubu a návrat.
  Zaznamenané sloučení nových změn autora bez úniku úprav OTA do jádra.
- [ ] **M5 – další zařízení.** Postupně přidávejte služby podle případů
  použití. Samostatně otestujte I²C a ventilátor, bezpečné vypnutí a UDP.
  Každé rozhraní musí mít vlastní testy a dokumentaci.
- [ ] **M6 – předvedení a předání.** Dlouhodobý záznam stability, srovnání
  výkonu, ukázka instalace, tabulka podporovaných desek, diskuse s autorem
  a návrh malých navazujících PR. Každý PR musí být sestavitelný a testovatelný.

### Povinné srovnání před uzavřením etapy

Na stejné desce se stejnou kartou, konfigurací a zátěží porovnejte originál,
sestavení bez pluginů, prázdného správce, aktivní LED a zatíženou frontu.
Před vyhodnocením stanovte podle opakovaných výchozích běhů přípustnou
odchylku a časový rozpočet. Zaznamenejte velikost obrazu, volnou a špičkovou
RAM, čas startu, časy snímků včetně nejhorších případů, výpadky zvuku,
latenci I/O, počet zahozených zpráv a dobu obsluhy pluginů. Ověřte opakované
zapnutí a vypnutí, přepínání konfigurací, hry s přístupy na disk, dlouhý
běh a obnovu po chybě. Při regresi etapu neuzavírejte bez vyřešení příčiny.

Využijte [návod k sestavení](../BUILDING.md), `tools/tests/run_led_test.sh`
a testy v `tools/tests/update/`. Hostitelské testy, QEMU a fyzické desky
vykazujte odděleně. Neověřenou kombinaci označte jako neověřenou.

| Etapa | Základ a prostředí | Důkaz | Otevřené body |
|---|---|---|---|
| M0 | 61cb092, statická kontrola zdrojů | Tento plán a pravidla větve | Volba technologie, měření a veškeré zkoušky na deskách |
| M1 | Pi 4, DEV1 IPF4 a M1 IPF4, Mac | [Měření a rozhodnutí](M1.md) | Úplná zátěžová matice, RAM, zvuk, doba startu a I/O |
| M2, část 1 | 8a08555, Mac a křížový překlad objektů pro Pi 4 | [Testy kompatibility](COMPATIBILITY.md), [návod SDK](../../plugin-sdk/README.md) | Čtení více balíčků z karty, souhlas a obnova na Pi, časovač, log, měření |
