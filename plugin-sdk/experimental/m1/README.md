# M1 – experiment s externími moduly

Tento adresář obsahuje izolovaný experiment. Běžné sestavení Pi4000 jej
nepoužívá. Rozhraní zatím není určeno k distribuci pluginů.

## Test na počítači

Spusťte `bash plugin-sdk/experimental/m1/test.sh` s Pythonem 3,
Node.js a překladačem C s podporou ASan a UBSan. Skript v dočasné složce
vygeneruje standardní moduly Wasm a sdílenou knihovnu C, ověří moduly
v Node.js, načte obě varianty v procesu testu a změří jejich obsluhu.
Pro měření použijte první běh bez sanitizérů. Čas načtení knihovny zahrnuje
i práci zavaděče hostitelského systému.

## Co se spouští

Každý modul exportuje pouze `tick(i32) -> i32`. Vstupem je simulovaná
aktivita disků (bit 0) a motoru disket (bit 1). První příklad vrací
bit 0, druhý obrací oba nejnižší bity. Výstup je pouze číslo. Nezapisuje
se na piny. Příklady lze vyrobit příkazem `python3 examples.py ADRESÁŘ`
z tohoto adresáře. Cílový adresář musí existovat.

Interpret přijímá přesnou hlavičku z vm.c, jedinou funkci bez lokálních
proměnných, instrukce local.get 0, i32.const 0 až 63, i32.add, i32.sub,
i32.and, i32.or, i32.xor, loop bez výsledku a vnoření, br 0
s prázdným zásobníkem a end. Limit je 128 bajtů celého souboru, osm
hodnot na zásobníku a 64 instrukcí na volání. Bez importů, lineární
paměti, ukazatelů a systémových volání. Jde o omezený výzkumný profil,
nikoli o obecný runtime pro výstup kompilátorů C nebo Rust.

## Zkouška na Pi 4

Do jednorázové kopie sestavení přidejte vm.c, native.c, pi4.c a vm.h
k souborům v machine/arm. Přilinkujte všechny tři zdroje k Emu68.elf.
V servisní smyčce jádra 2 za bm_led_service() zavolejte m1_service().
Nespouštějte při tom aktualizaci. Pouze pro tuto zkoušku očekává program
oba moduly v amiga/config na datovém oddílu. Ověřte jejich zpětné čtení
a před odstraněním porovnejte obsah. Tato složka je dostupná přes
původní webové rozhraní a nepatří do návrhu produkčního zavaděče.

Po deseti sekundách načte měřicí kód každý soubor právě jednou.
Přibližně 50krát za sekundu provede po 16 voláních každé varianty.
V logu hledejte řádky začínající [M1]. Pořadí hodnot je disk, flip,
nativní flip. Čas v ns na volání je ticks × 10⁹ / hz / calls.
Max16 udává nejdelší dávku šestnácti volání v taktech časovače.
Po 1 500 dávkách se měření zastaví. Nativní funkce je na Pi přilinkovaná,
žádný strojový kód z datového oddílu se nespouští.

Před vyhodnocením jsme podle čtyř 30sekundových oken DEV1 na Pi 4
stanovili pro klidovou zkoušku meze 49,9–50,1 FPS v průměru, nula
vynechaných snímků, nejvýše 21 ms mezi snímky a nulový počet chybných
výsledků. Cílový rozpočet měřených výpočtů je 100 µs na dávku všech
tří variant dohromady. Konzervativně sečtěte maxima jednotlivých variant.
Čtení z SD měřte samostatně. Zkouška nevypovídá o výkonu během hry.
