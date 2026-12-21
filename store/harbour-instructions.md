# Jolla Harbour -lähetysohjeet (Sähkönseuranta)

Kun uusi versio on valmis (tag + release + RPM:t kohdallaan), täytä Harbour-lomake näin.

## Polku
1. Kirjaudu https://harbour.jolla.com
2. "My content" → Sähkönseuranta → "Submit new version" (tämä vie suoraan lomakkeelle; erillistä "Upload new version" -nappia ei välttämättä näy)
3. Täytä kentät, liitä binäärit, Submit → QA → julkaisu

## Kenttä kentältä

| Kenttä | Mitä laitetaan |
|---|---|
| Description | `description-fi.md` (FI-välilehti) / `description-en.md` (EN) — pelkkä teksti, copypaste sellaisenaan |
| Summary | `summary-fi.md` / `summary-en.md` (max 200 merkkiä) |
| Recent changes | `recent-changes-fi.md` / `recent-changes-en.md` |
| Category | Utilities |
| Package name | lukittu: `harbour-sahkonseuranta` |
| Binaries | `RPMS/harbour-sahkonseuranta-<versio>-1.armv7hl.rpm` **ja** `...-1.aarch64.rpm` |
| From OS version | **Jätä tyhjäksi / default** — havaitut versiot 3.4.0.* … 5.1.0.* käyvät kaikki |
| Device type | Phone |
| Icon | `store/icon-172x172.png` (172×172) |
| Screenshots | `store/screenshots/01-main-page.png` (1080×2400); lisää halutessasi toinen kuva samasta kansiosta |
| Cover image | `store/screenshots/cover-1080x540.png` (1080×540) |
| Website | tyhjä tai https://github.com/Zesseth/Sahkonseuranta |
| Email | oma sähköposti (Jolla ottaa yhteyttä QA:n yhteydessä) |
| Privacy policy | https://github.com/Zesseth/Sahkonseuranta/blob/main/PRIVACY.md |
| Open source project URL | https://github.com/Zesseth/Sahkonseuranta |
| License | AGPL-3.0-or-later (lomakkeessa oma kenttä — ei kuvaukseen) |
| Publish the app | "Immediately after QA" |
| Message to QA | ks. alla |

## Versiointi (tärkeää)
- Päivityksessä **RPM Version pitää kasvaa** (esim. 1.2.0 → 1.2.1), pelkkä Release ei riitä.
- **Release = 1** aina store-julkaisussa; Releaseä nostetaan vain kehitysasennuksissa (sama versionimi ei mene pkconille kahdesti).
- Binäärit eivät mene git-repoon (gitignore: `RPMS/`, `*.rpm`) — ne menevät GitHub-releasen assetteihin ja Harboriin.

## Message to QA (suomeksi, voi copypasteta)
```
Ei tunnuksia eikä salasanoja; appi pyytää vain Internet-luvan.
Uutta versiossa 1.3.0: hintatason vaihtumisen ilmoitukset ja kuvaajan
hintarajaviivat arvoineen. Ilmoitusten tarkistus: kytke Asetuksista
"Ilmoita notifikaatiolla" päälle ja pidä sovellus auki varttitunnin
hintavaihteen yli — jos hinta ylittää asettamasi rajan, ilmoitus tulee.
Kuvaajassa hintarajojen viivat ja niiden arvot näkyvät Y-akselilla, ja
palkkia painamalla näkyy palkin ajankohta ja hinta.
```

## Tarkistuslist ennen Submit
- [ ] Version kasvanut (spec/yaml/CMakeLists samat)
- [ ] `sfdk check` 0 errors
- [ ] Molemmat arch-RPM:t mukana (armv7hl + aarch64)
- [ ] Kuvat oikeista kokoluokista (≥1080 px leveä, ikoni 172×172, cover 1080×540)
- [ ] Tekstit copypastettu store/*.md -tiedostoista sellaisenaan
