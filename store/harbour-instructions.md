# Harbour-lähetys — copy-paste-ohje portaalin kenttäjärjestyksessä

Täytä lomake osoitteessa https://harbour.jolla.com:
**My content → Sähkönseuranta → Submit new version** ja etene ylhäältä alas
tässä järjestyksessä. Jokaisen kentän sisältö on valmiina tiedostossa tai
tässä ohjeessa — kopioi sellaisenaan.

Store-materiaalien tiedostot on nimetty portaalin kenttäjärjestyksen mukaan
(01 = Description, 02 = Summary, 03 = Recent changes, 08 = Message to QA).

## 1. Description (Kuvaus)
- **FI-välilehti:** kopioi tiedoston `01-description-fi.md` koko sisältö
- **EN-välilehti:** kopioi tiedoston `01-description-en.md` koko sisältö

## 2. Summary (Tiivistelmä, max 200 merkkiä)
- **FI:** `02-summary-fi.md`, **EN:** `02-summary-en.md` — kopioi koko sisältö

## 3. Recent changes (Muutokset tässä versiossa)
- **FI:** `03-recent-changes-fi.md`, **EN:** `03-recent-changes-en.md` — kopioi koko sisältö
- Tiedostoissa on **vain tämän version (1.4.0) muutokset**; vanhempien
  versioiden tekstit säilyvät git-historiassa
  (`git show v1.3.0:store/03-recent-changes-fi.md` tms.).

## 4. Yleiset valinnat
| Kenttä | Arvo |
|---|---|
| Category | **Utilities** |
| Binaries | lataa molemmat: `RPMS/harbour-sahkonseuranta-1.4.0-1.armv7hl.rpm` ja `RPMS/harbour-sahkonseuranta-1.4.0-1.aarch64.rpm` (repo-juuren `RPMS/`-kansio, gitignorettu; samat tiedostot myös GitHub-releasen liitteinä) |
| From OS version (Compatibility) | **jätä tyhjäksi / default** — havaitut versiot 3.4.0.* … 5.1.0.* käyvät kaikki |
| Device type | **Phone** |
| Package name | lukittu: `harbour-sahkonseuranta` |

## 5. Visual Assets
| Kenttä | Tiedosto |
|---|---|
| Icon | `icon-172x172.png` (172×172) |
| Screenshots | `screenshots/01-main-page.png` (1080×2400, päivitetty 1.3.0:n ulkoasuun: otsikko "Pörssisähkö", kynnysviivat Y-akselin arvoilla; pääsivun ulkoasu ei muuttunut 1.4.0:ssa). **Lisää toinen kuva (esim. asetussivu uuden "Taustapäivitys"-osion kera) kun se on otettu** — julkaisuchecklist vaatii vähintään 2 kuvaa, kumpikin vähintään 1080 px leveä |
| Cover image | `screenshots/cover-1080x540.png` (1080×540) |

Kuvan ottaminen emulaattorissa: lipstickin screenshot-API (root, session bus):
```
ssh -p 2239 root@127.0.0.1 \
  "DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/100000/dbus/user_bus_socket \
   dbus-send --session --print-reply --dest=com.jolla.lipstick \
   /org/nemomobile/lipstick/screenshot \
   org.nemomobile.lipstick.saveScreenshot string:/home/defaultuser/Pictures/shot.png"
```
Natiivikuva on 720×1600 → skaalaa 1.5× (1080×2400) Lanczosilla + kevyt
unsharp mask, jotta teksti pysyy terävänä. VirtualBoxin oma kaappaus on vain
puoli resoluutiota — älä käytä sitä store-kuvaan. Oikealla laitteella käytä
järjestelmän screenshot-elettä.

## 6. Contact Details
| Kenttä | Arvo |
|---|---|
| Email | **oma sähköpostiosoite** (Jolla ottaa yhteyttä QA:n yhteydessä; pidetään repo ulkopuolella) |
| Website | https://github.com/Zesseth/Sahkonseuranta |
| Privacy policy | https://github.com/Zesseth/Sahkonseuranta/blob/main/PRIVACY.md |
| Open source project URL | https://github.com/Zesseth/Sahkonseuranta |
| License | **AGPL-3.0-or-later** (lomakkeen oma kenttä — ei kuvaukseen) |

## 7. Publish settings
Oma valintasi — ei valmisteltu tähän ohjeeseen. (Aiemmin käytetty
"Immediately after QA".)

## 8. Message to QA
Kopioi tiedoston `08-message-to-qa.md` koko sisältö.

## Versiointi (tärkeää)
- Päivityksessä **RPM Version pitää kasvaa** (esim. 1.3.0 → 1.4.0), pelkkä
  Release ei riitä.
- **Release = 1** aina store-julkaisussa; Releaseä nostetaan vain
  kehitysasennuksissa.
- Binäärit eivät mene git-repoon (gitignore: `RPMS/`, `*.rpm`) — ne menevät
  GitHub-releasen assetteihin ja Harboriin.

## Tarkistuslista ennen Submit
- [ ] Version kasvanut (spec/yaml/CMakeLists samat: **1.4.0**, Release 1)
- [ ] `sfdk check` 0 errors molemmille arch-RPM:ille (ajettava uusille
      1.4.0-RPM:ille; 1.3.0:lle varmistettu 21.12.2026: armv7hl + aarch64,
      kummallekin 0 errors omassa build-kontekstissaan)
- [ ] Molemmat arch-RPM:t mukana (armv7hl + aarch64)
- [ ] Screenshots ajantasalla (1080×2400) ja mielellään vähintään 2 kuvaa
- [ ] Ikoni 172×172 ja cover 1080×540 mukana
- [ ] Tekstit copypastettu tiedostoista sellaisenaan (FI- ja EN-välilehdet)
