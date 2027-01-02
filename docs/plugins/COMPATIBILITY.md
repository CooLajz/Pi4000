# Kompatibilita pluginů Pi4000

**Pracovní pravidla pro M2.** Cílem je, aby uživatel po běžné aktualizaci
firmwaru nemusel shánět nový plugin, znovu jej sestavovat ani obnovovat jeho
nastavení. Během vývoje to ověřujte na stejných bajtech starého balíčku.

V době přípravy návrhu nebylo ve vydáních autora do 2.08 ani ve vydáních
forku nalezeno distribuované rozhraní pro tyto pluginy. M1 a M2 jsou
experimenty. Čísla 1.0 v příkladech slouží k ověření pravidel. Před prvním
veřejným vydáním ověřte historii distribuce znovu a zaznamenejte skutečně
podporované verze. Interní formáty do této množiny automaticky nepatří.

## Co musí zůstat stabilní

| Údaj | Význam při aktualizaci |
|---|---|
| Verze firmwaru | Slouží pro diagnostiku. Změna čísla Pi4000 sama neovlivní rozhodnutí. |
| `id` | Trvalá identita pluginu a klíč k jeho nastavení. Název zobrazený v menu se může změnit. |
| `version` | Verze vydání pluginu ve tvaru `x.y.z`. Sama neurčuje požadavky na hostitele ani oprávnění. |
| `format` | Gramatika manifestu a soubory balíčku. Čtečka musí daný formát výslovně podporovat. |
| `profile` | Přesný způsob spuštění, povolené instrukce, vstupy, výstupy a meze. |
| `api` | Minimální verze rozhraní hostitele v dané hlavní řadě. |
| `[requires]`, `[optional]` | Minimální verze každé služby samostatně. Změna jedné služby nevyžaduje změnu všech ostatních. |
| `config` | Verze schématu nastavení konkrétního pluginu. Vynechte ji, pokud plugin nastavení nemá. |

Porovnávejte čísla po složkách. Požadavek 1.9 splní 1.9 i 1.10. Verze
2.0 jej sama nesplní. Hostitel může současně nabídnout adaptér řady 1
a řady 2. Pro každou dvojici profilu a hlavní řady API zveřejněte jediný
adaptér s nejvyšší skutečně podporovanou vedlejší verzí. Každý adaptér
má vlastní nabídku služeb. Nekombinujte požadavky mezi adaptéry.

- V rámci stejné hlavní řady přidávejte funkce se zachováním všech
  starých významů. Zachovejte i jednotky, pořadí bajtů, platnost, chybové
  stavy, oprávnění, životnost dat a chování při resetu. Změna z motoru
  disketové mechaniky na zápis na disketu vyžaduje nový signál.
- Změnu jediného údaje izolujte do jeho služby. Při změně binárního
  rozhraní použijte nový profil. Starou variantu poskytujte v adaptéru,
  dokud patří mezi podporované. Pokud starou funkci nelze věrně zajistit,
  ohlaste nedostupnost. Nepoužívejte náhradní hodnotu s jiným významem.
- Vyšší verze smí rozšířit nabídku. Zachovejte minimální limity již
  podporovaného profilu. Při nutné výjimce kvůli bezpečnosti popište
  konkrétní důvod, dotčené verze a postup pro uživatele.
- Před ukončením podpory uveďte v přehledu vydání náhradu, poslední
  podporovanou verzi, dopad na konfiguraci a postup návratu. Po dobu
  podpory uchovávejte zkoušky původních balíčků. Změna čísla verze
  firmwaru ani sloučení změn autora nejsou důvodem k vyřazení adaptéru.

## Jak omezit zásahy do Pi4000

Při změně autora upravte pouze převod mezi interním zdrojem a službou.
Využijte již existující data. Jádro předá snímek stavu nebo krátkou událost.
Správce řeší výběr adaptéru, přístup, časové limity a životní cyklus.
Znalost zařízení, jeho protokolu a vzhledu patří do balíčku.

Rozhraním pluginu jsou pojmenované služby a definovaný přenos dat.
Struktury C, ukazatele, čísla položek interní tabulky, adresy registrů
a privátní funkce zůstávají uvnitř hostitele. Změna jejich uspořádání
nesmí změnit data, která obdrží plugin. U nových služeb zdokumentujte typ,
jednotku, platnost, dobu vzorku, chování při přetečení a maximální náklady.
Přidejte příklad i zkoušku výpadku služby. Rozhodnutí o kompatibilitě
používejte společně v nástroji SDK a v budoucím správci na desce.

## Co se stane s jedním balíčkem

| Situace | Výsledek |
|---|---|
| Novější hostitel stále nabízí potřebné rozhraní | Stejný balíček funguje se stejnými schválenými vstupy. |
| Chybí povinná služba nebo vyhovující verze | Aktivace se zastaví. Diagnostika uvede službu, požadovanou verzi a řádek. |
| Chybí volitelná služba nebo oprávnění | Zbytek pluginu běží. Příslušný vstup je neplatný. |
| Po aktualizaci se objeví dříve nedostupná služba | Bez dřívějšího výslovného souhlasu zůstane nepřístupná. |
| Nový nebo změněný balíček | Vyžaduje souhlas i při zachování ID a čísla verze. |
| Neznámý formát, profil, hlavní řada API nebo chybný program | Balíček se nespustí. Ostatní lze nadále používat. |
| Vyčerpání rozpočtu instrukcí | Zastaví se jen příslušná instance. Její výsledek se nepoužije. |
| Příliš nová konfigurace nebo chybějící převod ze starší | Aktivace se zastaví bez přepsání dat. |

Kontrola balíčku nespouští program. Oprávnění platí pro konkrétní obsah.
Pro formát 1 se počítá SHA-256 z posloupnosti `Pi4000/package/1`, nulového
bajtu, původních bajtů manifestu, nulového bajtu a původních bajtů Wasm.
Tento otisk zachytí i změnu komentáře. Původ autora tím nelze ověřit.
Schválení je v prototypu pouze v paměti. Bity oprávnění se vztahují
k pořadí deklarací v daném manifestu. Do souhlasu lze zahrnout pouze
dostupné položky. Po kontrole se spouští vlastní kopie ověřených instrukcí.

Ještě před trvalým uložením souhlasu doplňte verzovaný záznam, odvolání,
ověření konkrétních prostředků a řešení konfliktů. Souhlas s jedním pinem
nesmí povolit jiný pin při změně nastavení. Každý další soubor ovlivňující
chování nebo obrazovku schválení musí být pokryt pravidly příslušného
formátu. Při neúplném čtení nic nespouštějte. Všechny kolidující balíčky
vyřaďte před aktivací. Nouzové vypnutí zkontrolujte před čtením balíčků.

## Nastavení a návrat

Konfiguraci uchovávejte odděleně od instalace. Při první instalaci použijte
aktuální schéma. Rozlišujte nepřítomný soubor, chybu čtení a nepodporované
schéma. Prototyp dostává číslo schématu od volajícího, nula vyjadřuje
výhradně nepřítomnost souboru. Při shodě lze pokračovat. Při rozdílu
prototyp vrátí důvod a do souboru nezasahuje. Dosud nemá čtečku nastavení
ani žádnou migraci.

Před zavedením zápisu vyžadujte ověření celého souboru, zápis do nové kopie,
kontrolu výsledku a možnost obnovit poslední použitelnou dvojici balíčku
a konfigurace i po výpadku napájení. Ověřte přímý přechod ze všech
podporovaných verzí, plnou kartu, poškozený soubor a návrat. Starší plugin
nesmí přepsat novější schéma výchozím nastavením. Před prvním vydáním
odstraňte případné převody výhradně interních dat.

## Přesný rozsah prototypu M2

- Formát 1 používá `plugin.ini` a `plugin.wasm`. Ostatní soubory nástroj
  neinterpretuje. Ukázku najdete v [návodu SDK](../../plugin-sdk/README.md).
- Manifest má nejvýše 2 048 bajtů, řádek 127 bajtů bez konce řádku.
  Čtečka přijímá LF, CRLF a volitelný úvodní UTF-8 BOM. Ignoruje mezery
  a tabulátory na krajích, prázdné řádky a celé řádky komentářů začínající
  `#` nebo `;`. První sekce je `[plugin]`. Další dvě jsou volitelné.
  Neznámé položky v hlavičce, neznámé sekce a duplicity jsou chybou.
- ID odpovídá názvu adresáře bez rozlišení velikosti písmen. V manifestu
  musí obsahovat alespoň dvě části oddělené tečkou. Používejte malá písmena
  ASCII, číslice a spojovníky uvnitř částí. `disabled.flag` je vyhrazeno.
  ID a zobrazovaný název mají nejvýše 63 bajtů, název používá tisknutelné
  ASCII. Pro plnohodnotné menu zbývá vyřešit lokalizaci.
- Profil a názvy služeb mají nejvýše 31 bajtů. Celkem lze uvést 16 služeb.
  Číselné složky verzí jsou desetinné v rozsahu 0 až 65 535 bez úvodních
  nul. Hlavní řada API a služeb i číslo schématu začínají jedničkou.
- Profil `wasm.tick.v1` používá omezení [M1](M1.md), nejvýše 128 bajtů
  programu, osm hodnot na zásobníku a 64 instrukcí na volání. Stav disků
  a motoru obsazuje bity 0 a 1, platnost bity 4 a 5. Zbylé bity jsou
  nulové. Rozšíření o stavové ovladače, další signály a přenos větších dat
  vyžaduje návrh širšího profilu a ověření nákladů před stabilizací SDK.

## Kontrola před sloučením a vydáním

```sh
bash plugin-sdk/experimental/m1/test.sh
bash tools/tests/plugins/run.sh
```

[Referenční balíček](../../tools/tests/plugins/v1.h) obsahuje pevné bajty
a očekávaný souhlas. Nepřegenerovávejte jej aktuálním SDK. Pro další
podporované verze přidávejte samostatné vzorky. Od prvního vydání
používejte také původní distribuované balíčky, uložené konfigurace a
zaznamenané očekávané chování pro všechny podporované přechody.

Na Macu prošly u revize `8a08555` testy se zapnutou optimalizací i s ASan
a UBSan. Stejný balíček prošel simulací 1.0 → 1.10 souběžně s řadou 2 → 1.0.
Test pokrývá jiné pořadí služeb, samostatnou řadu 2, změnu oprávnění,
nekompatibilní konfiguraci, vyčerpání rozpočtu a 40 960 změn nebo zkrácení
manifestu. V dočasné kopii zachytil i záměrnou záměnu disků a motoru.

Překlad jednotlivých objektů pro Cortex-A72 v režimu big-endian s GCC
15.2.Rel1 a `-O2` vykázal 2 083 B pro čtečku, 929 B pro kompatibilitu
a 1 017 B pro adaptér. Údaje zahrnují kód a konstanty těchto objektů.
Interpret M1 a knihovna `bm_crypto` jsou počítány zvlášť. Skutečná velikost
firmwaru, běh na Pi, práce s kartou, zátěž a chování skutečných zařízení
zůstávají pro M2 neověřené.
