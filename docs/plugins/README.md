# Pi4000 – práce na větvi plugins

Před změnou podpory pluginů si přečtěte [plán vývoje](PLAN.md),
[pravidla kompatibility](COMPATIBILITY.md) a [pravidla autora](../../CONTRIBUTING.md).
Pro vlastní ukázku začněte [návodem SDK](../../plugin-sdk/README.md).
Tento soubor patří pouze do forku.

- Začněte prvním nesplněným krokem dohodnuté etapy. Plán není povolením
  k vydání firmwaru, změně SD karty ani otevření issue nebo PR.
- Udržujte větev `plugins` přenositelnou na původní projekt. Úpravy OTA,
  označení edice a číslování forku patří pouze do odvozené větve `plugin-edition`.
- Kód konkrétních zařízení ponechte mimo jádro. Každý zásah do původního
  souboru zdůvodněte v přehledu změn. Neměňte nesouvisející kód ani formátování.
- Při změně rozhraní upravte společně SDK, příklady, dokumentaci a testy.
  Před ukončením etapy aktualizujte stav, důkazy a otevřené otázky v plánu.
- Před sloučením i po převzetí změn autora spusťte
  `bash plugin-sdk/experimental/m1/test.sh` a `bash tools/tests/plugins/run.sh`.
  Referenční balíčky zachovejte beze změny. Pro nový profil přidejte další.
  Stejné příkazy obsahuje [kontrola forku](../../.github/workflows/plugin-compatibility.yml)
  pro větve `plugins`, `feature/plugin-*` a návrhy změn do `plugins`.
- Rozlišujte výsledky z počítače, emulátoru a fyzické desky. Selhání nebo
  chybějící ověření zaznamenejte výslovně. Nikdy neodvozujte povolení
  k odpojení napájení z časovače, LED nebo samotného stavu menu.
- Před commitem ověřte seznam souborů. Nepřidávejte uživatelská média,
  obrazy karet, logy ani lokální testovací data.
