# Pi4000 – práce na větvi plugins

Před změnou podpory pluginů si přečtěte [plán vývoje](PLAN.md)
a [pravidla autora](../../CONTRIBUTING.md). Tento soubor patří pouze do forku.

- Začněte prvním nesplněným krokem dohodnuté etapy. Plán není povolením
  k vydání firmwaru, změně SD karty ani otevření issue nebo PR.
- Udržujte větev `plugins` přenositelnou na původní projekt. Úpravy OTA,
  označení edice a číslování forku patří pouze do odvozené větve `plugin-edition`.
- Kód konkrétních zařízení ponechte mimo jádro. Každý zásah do původního
  souboru zdůvodněte v přehledu změn. Neměňte nesouvisející kód ani formátování.
- Při změně rozhraní upravte společně SDK, příklady, dokumentaci a testy.
  Před ukončením etapy aktualizujte stav, důkazy a otevřené otázky v plánu.
- Rozlišujte výsledky z počítače, emulátoru a fyzické desky. Selhání nebo
  chybějící ověření zaznamenejte výslovně. Nikdy neodvozujte povolení
  k odpojení napájení z časovače, LED nebo samotného stavu menu.
- Před commitem ověřte seznam souborů. Nepřidávejte uživatelská média,
  obrazy karet, logy ani lokální testovací data.
