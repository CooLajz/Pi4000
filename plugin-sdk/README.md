# Pi4000 – první plugin na počítači

Tato pracovní verze SDK umožňuje vytvořit a vyzkoušet jednoduchý ukazatel
aktivity. Vstupy jsou simulované. Běžný firmware Pi4000 zatím tyto balíčky
nenačítá. Na SD kartu nic nekopírujte.

## Vyzkoušejte si ukazatel

V kořeni repozitáře spusťte následující příkazy. Potřebujete Python 3.9+
a překladač C11 dostupný jako `cc`. Balíčky z internetu ani vývojové
prostředí pro Raspberry Pi nejsou potřeba.

```sh
python3 plugin-sdk/preview.py new org.example.monitor --source both
python3 plugin-sdk/preview.py check org.example.monitor
python3 plugin-sdk/preview.py simulate org.example.monitor
```

- `new` vytvoří složku s popisem `plugin.ini` a programem `plugin.wasm`.
  Zvolte vlastní jedinečné ID, např. `cz.example.panel`. Rodičovská složka
  musí existovat. Nástroj odmítne přepsat existující balíček.
- `check` zkontroluje popis, verze služeb a instrukce programu bez spuštění.
  U chybějící povinné služby vypíše její název, verzi a řádek.
- `simulate` povolí dostupné vstupy pouze po dobu zkoušky. Výsledek
  popisuje logické kontrolky. Žádné piny se nemění.

```text
drive=0 motor=0 -> 0
drive=1 motor=0 -> 1
drive=0 motor=1 -> 2
drive=1 motor=1 -> 3
```

Parametr `--source drive` sleduje aktivitu disků včetně CD, `--source motor`
běh motoru disketové mechaniky a `--source both` oba signály. Hodnota 2
označuje zapnutou druhou kontrolku. Běh motoru sám o sobě nedokládá zápis.
Soubor `disabled.flag` vedle složek pluginů zablokuje simulaci. Kontrola
bez spuštění zůstane dostupná.

## Jak upravit první plugin

Popis a program mají různé úlohy. Program určuje chování, popis uvádí
jeho potřeby. Přesuňte v ukázce s oběma signály řádek `floppy.motor=1.0`
do samostatné sekce `[optional]`. Zkuste následující podobu souboru
`org.example.monitor/plugin.ini`.

```ini
[plugin]
format=1
id=org.example.monitor
name=Activity Monitor
version=0.1.0
profile=wasm.tick.v1
api=1.0

[requires]
drives.activity=1.0

[optional]
floppy.motor=1.0
```

Nyní změňte jen `floppy.motor=1.0` na `floppy.motor=2.0` a zopakujte
`check` a `simulate`. Uvidíte `unavailable`. Disková kontrolka stále funguje,
výsledky jsou 0, 1, 0, 1. Přesunete-li stejný požadavek do `[requires]`,
kontrola odmítne aktivaci. Pro další práci vraťte ukázku do původního stavu.

## Pravidla pro vývojáře a AI

1. Vyberte nejnižší potřebnou verzi každé služby. V tomto simulátoru jsou
   k dispozici pouze `drives.activity` a `floppy.motor`, obě 1.0.
   Verze Pi4000 ani model desky se v manifestu neuvádějí.
2. Do `[requires]` zapište služby nutné pro smysluplnou funkci. Pro každou
   položku `[optional]` popište chování při výpadku a vyzkoušejte ho.
   Ukázkový program nechává kontrolku s neplatným vstupem zhasnutou.
3. Pro změnu výpočtu vycházejte z [generátoru](preview.py) a
   [omezeného profilu Wasm](experimental/m1/README.md). Rozhraní
   `tick(i32) -> i32` přenáší stav disků a motoru v bitech 0 a 1.
   Bity 4 a 5 určují platnost odpovídajících údajů. Při chybějící platnosti
   se příslušný stav vynuluje. Výsledek je číslo pro simulátor.
4. Neodvozujte další služby z názvů funkcí emulátoru. Při chybějícím údaji
   popište konkrétní požadavek, jednotku, platnost a očekávaný výsledek.
   GPIO, displeje, menu a ukládání nastavení jsou v [plánu](../docs/plugins/PLAN.md).
5. Spusťte kontrolu i simulaci. Nástroj používá stejnou knihovnu C jako
   [testy kompatibility](../tools/tests/plugins/run.sh). Zatím vyžaduje
   pracovní kopii projektu. Samostatně distribuovatelné SDK teprve vznikne.

Přesné limity, verze a pravidla pro aktualizace najdete v
[pravidlech kompatibility](../docs/plugins/COMPATIBILITY.md).
