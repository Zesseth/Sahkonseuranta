Versio 1.3.0:
- Lisätty hintatason vaihtumisen ilmoitukset (issue #51): järjestelmäilmoitus, kun hintataso vaihtuu (halpa / keskitaso / kallis). Oletuksena pois päältä — kytke päälle Asetuksista ("Ilmoita notifikaatiolla"). Ilmoituksia tarkistetaan kun sovellus on auki; Harbour-sovellukset eivät voi toimia taustalla
- Korjattu asetusten tallentuminen sovelluksen ja puhelimen uudelleenkäynnistyksissä laitteella (issue #47)
- Kuvaaja: hintarajojen viivat ovat nyt yhtenäiset värilliset viivat, joiden arvot näkyvät Y-akselilla (issue #52)
- Kuvaaja: palkkia painamalla näkyy sen päivä, kellonaika ja hinta palkin yläpuolella — myös vieritettynä (issue #53)
- Kuvaaja: vierityskohta ei enää hyppää takaisin "nyt"-hetkeen jokaisen päivityksen yhteydessä (issue #54)
- Kuvaaja: hintarajaviivat päivittyvät heti asetuksia muutettaessa; sivun otsikko on nyt vain "Pörssisähkö"
- Events View -widget poistettu (issue #46): Jolla Store ei voi toimittaa sitä (Harbour-validaattori hylkää lipstick-rekisteröintipolun), joten se ei olisi koskaan toiminut Store-asennuksessa

Versio 1.2.2:
- Korjattu viikonpäivälyhenne aikateksteissä (kuvaajan aikaväli, alin/ylin kellonaika) — oli yhden päivän pielessä (maanantai näkyi sunnuntaina)

Versio 1.2.1:
- Korjattu tuntinäkymän (1 h) x-akselin merkintöjen päällekkäisyys oikeassa reunassa (issue #37): merkinnät seuraavat nyt palkkeja koko vieritettävällä alueella, keskiyön merkintä ("Su") ja seuraavan päivän tunnit näkyvät

Versio 1.2.0:
- Korjattu hintakuvaajan alareunan leikkautuminen Jolla Phone -laitteistolla (issue #31)
- Lisätty pystyviiva keskiyön kohdalle kuvaajassa (issue #32)
- Akselin valkoinen "nyt"-piste poistettu; nykyinen palkki korostetaan vahvemmalla reunalla
- Asetukset -> Tietoja: hinnat sisältävät ALV 25,5 %, eivät siirtomaksuja eikä sähköveroa
