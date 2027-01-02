Ei tunnuksia eikä salasanoja; appi pyytää vain Internet-luvan.
Uutta versiossa 1.4.0: valinnainen taustapäivitys ja kannen
päivitysajankohta.

Taustapäivityksen testaus: pidä puhelin hereillä (älä lukitse
näyttöä — taustapäivitys ei herätä lepotilassa olevaa puhelinta).
Valitse Asetuksista "Taustapäivitys" → "Päivitysväli" → 15 min
(oletuksena pois päältä) ja pienennä sovellus niin, että kansi
näkyy. Onnistumisen merkki on kannen alakulman päivitysajan
eteneminen muutama sekunti varttitunnin rajan jälkeen — hinta voi
pysyä samana, jos peräkkäiset hinnat ovat yhtä suuret.
Taustapäivitys ei lähetä ilmoituksia.

Ilmoitusten testaus: valitse hinnoittelutarkkuudeksi 15 min ja
katso kuvaajasta sopiva varttitunnin raja — sellainen, jonka kahden
vartin hinnat voidaan erottaa kokonaisen sentin kynnyksellä
(hintarajat ovat kokonaisia senttejä, joten esim. 4,21 ja 4,87
snt/kWh eivät voi olla eri tasoilla; valitse tarvittaessa myöhempi
raja). Säädä hintarajat niin, että rajan kaksi varttia ovat eri
hintatasoilla, kytke "Ilmoita notifikaatiolla" päälle ja pidä
sovellus aktiivisena etualalla rajan yli — ilmoitus tulee, kun
hintataso vaihtuu. Huom: sovelluksen käynnistyksen jälkeinen
ensimmäinen haku vain asettaa vertailutason (ei ilmoitusta), ja
hintarajojen tai tarkkuuden muuttaminen asettaa tason hiljaa
uudelleen — älä muuta niitä testin aikana. Ilmoituksia tarkistetaan
vain, kun sovellus on aktiivisena etualalla.
