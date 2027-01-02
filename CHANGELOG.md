# Changelog

[Deutsch](#deutsch) | [English](#english)

## Deutsch

Alle Mitspieler einer Runde brauchen dieselbe Version. Spielstände bleiben beim Aktualisieren erhalten. Neue Randomizer-Optionen und
Logik-Korrekturen gelten für neu gestartete Durchgänge, laufende bleiben, wie sie sind.

### v1.4.4 – Fehlersuche (2027-01-02)

Keine neuen Funktionen. 1.4.4, 1.4.3 und 1.4.2 können zusammen spielen. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Behoben
- **Absturz im Kampf gegen Onox als Drache**: Verloren seine Krallen ihre ganze Kraft, blieb das Spiel stehen. Schwerter prallen an ihnen ab, aber Kerne und Tiergefährten können ihnen nach dem Code des Originals schaden. Jetzt halten die Krallen immer.
- **Blaugraue Streifen neben dem Spielbild**: Seit 1.4.3 bekamen die Ränder nach dem Öffnen eines Menüs dessen letzte Farbe. Sie sind wieder schwarz.
- **Zu enge Zeilen in den Menüs**: In schmalen Fenstern (4:3 und kleiner) ragten lange Namen über ihre Zeile hinaus, zum Beispiel „Router-Port öffnen“, „Code einfügen“, „Sicher?“ in der Liste der Durchgänge und lange Titel in der Infobox. Sie werden jetzt verkleinert oder umbrochen.
- **Kleine Fenster**: Das Pausemenü nutzt das ganze Fenster, wenn das Spielbild zu klein dafür ist. Die Seiten der Einstellungen ragen nicht mehr über den Rand.
- Beim Freischalten hieß der Schatten-Link in jeder Sprache „Schatten-Link“, auf Englisch ist es wieder „Shadow Link“.
- Im Tracker war der Keimling über dem Rahmen oben angeschnitten, und die unterste Zeile lag in manchen Formaten zu nah am Rand.

### v1.4.3 – Ein neues Gewand für alle Menüs (2026-12-29)

Am Spiel und am Netzwerk ändert sich nichts: 1.4.3 und 1.4.2 können zusammen spielen. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Geändert
- **Alle Menüs sehen aus, als gehörten sie zum Spiel**: Start-Hub, Setup, Pausemenü, Tracker, Ringe, Erfolge, Einstellungen, Meldungen und die Statistik am Ende. Waldgrün, dunkles Holz und Pergament ersetzen das dunkle Blaugrau, jede Seite hat einen doppelten Goldrahmen mit Pixel-Ornamenten in den Ecken.
- Reiter sind Plaketten mit Goldkante, der offene ist ein goldenes Lesezeichen. Neben dem, was ausgewählt ist, steht ein kleiner goldener Pfeil.
- Im Tracker liegt Gefundenes auf Pergament und Fehlendes auf dunklem Holz. Der Fortschrittsbalken hat einen Goldrahmen mit einem Edelstein an jedem Ende.
- Neue Schriften: Almendra für Überschriften, Alegreya Sans für alles andere.
- Namen, die nicht in ihre Zeile passen, werden kleiner gesetzt statt abgeschnitten.
- Deutsche Texte: „Heldenhöhle“ statt „Heroenhöhle“, dazu Heldenmodus, Rennmodus, Musik mischen, Boss-Beute, Schatten-Link und „Fundorte“ statt „Checks“. Cheats und mehrere Einstellungen waren noch englisch.

#### Behoben
- Die Hinweiszeile ganz unten im Tracker hat jetzt immer Abstand zum Rand.
- In schmalen Fenstern (4:3) ragten Knöpfe der Kopfzeile ineinander.

### v1.4.2 – Kern-Bäume, Eingänge und verlässliche Hinweise (2026-12-29)

Alle Mitspieler brauchen 1.4.2. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Neu
- **Tab „Eingänge“** unter Pause > Items & Checkliste: alle 16 Dungeon-Eingänge mit ihrer Region. Bei gemischten Eingängen steht dort `???`, bis jemand hineingeht. Dann zeigt der Tab den Dungeon dahinter mit Schlüsseln, Großem Schlüssel und Essenz. Das bleibt gespeichert, und im Koop erfahren es alle sofort. In angefangenen Durchgängen trägt das Spiel die schon besuchten Dungeons nach.
- Im Hinweis-Log steht bei jedem Eintrag, ob er schon erreichbar ist.

#### Geändert
- **Kern-Bäume tragen im Randomizer immer**: Alle Bäume beider Welten sind von Anfang an ausgewachsen und bei jedem Betreten des Bildschirms voll. Bisher trugen sie in Holodrum nur in ihrer eigenen Jahreszeit, nach dem Ernten musste man erst acht andere Bildschirme besuchen, und der Baum auf der Sichelinsel fehlte, bis man ihn gepflanzt hatte.
- **Eulen nennen jetzt etwas Erreichbares**: Bisher zog jede Eule einen festen Gegenstand aus dem Seed, egal ob man schon hinkam, und nannte nur die Gegend. Jetzt nennt sie wie der gekaufte Hinweis das nächste Fortschritts-Item, das mit dem jetzigen Stand zu holen ist, mit genauem Fundort. Ist es gefunden, weiß sie das nächste.
- **Der gekaufte Hinweis rechnet genauer**: Er zählt nur, was wirklich geholt ist. Bisher galten Essenzen und andere nicht gemischte Dinge schon als vorhanden, sobald man hinkam. Was schon im Log steht, wird nicht noch einmal verkauft. Öffnet nur ein geschaffter Dungeon den Weg, sagt der Hinweis das.

#### Behoben
- In `spoiler.txt` klebten lange Ortsnamen am Namen des Gegenstands.

### v1.4.1 – Final Release (2026-12-28)

Die letzte große Version, die hier geplant ist: keine neuen Funktionen, nur Korrekturen und Prüfungen. Alle Mitspieler brauchen 1.4.1. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Behoben
- **Friendly Fire ausschalten wirkt sofort**: Schaltet der Host mitten im Spiel aus, stehen Betäubte gleich auf, Rückstoß und Sturmwirbel enden auf festem Boden, und Treffer, die noch unterwegs sind, zählen nicht mehr. Vorher lief eine Betäubung zu Ende, und ein K.o. kurz danach konnte noch Rubine kosten. Rubine, die schon am Boden liegen, bleiben liegen und können weiter aufgehoben werden.
- **Kein später Treffer nach dem Menü**: Wer getroffen wurde, während sein Pausemenü offen war, bekam den Schlag beim Schließen. Solche Treffer verfallen jetzt.
- **Rubine aufheben, während der andere im Menü ist**: Bisher musste man warten, bis er es schloss, und konnte sie dabei verlieren. Jetzt klappt es sofort.
- **Schalterstellung bleibt gleich**: Der Host gibt sie regelmäßig weiter, damit nach einem kurzen Verbindungsabbruch alle dasselbe haben.
- Wer noch eine ältere Version hat, bekommt beim Beitreten einen klaren Hinweis.

#### Sonst
- Die Anleitung für Entwickler in DEVELOPMENT.md beschreibt jetzt dieses Repository, vom Herunterladen bis zum ersten eigenen Bau.

### v1.4.0 – Friendly Fire und Magnethandschuhe (2026-12-27)

Alle Mitspieler brauchen 1.4.0. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Neu
- **Schalter „Friendly Fire / PvP“**: im Setup unter „Komfort & Regeln“ und unter Pause → Mehrspieler (F6). Nur der Host schaltet, jederzeit im laufenden Spiel, und alle bekommen sofort Bescheid. Ohne Zutun ist er aus.
- **Waffen treffen Mitspieler** im selben Raum: Schwert, Wirbelattacke, Bomben, Glutkerne und Somaria-Stab kosten Herzen, mit Rückstoß und kurzer Unverwundbarkeit. Der Schild hält leichte Treffer von vorn ab.
- **Rubine fallen heraus**: Bei harten Treffern (Bombe, Wirbelattacke, Meister-Schwert) 1 bis 10, bei einem K.o. 10 bis 30 eigene Rubine, nie mehr als vorhanden. Sie liegen 15 Sekunden am Boden, und jeder im Raum kann sie aufheben.
- **Betäuben und Wegwirbeln**: Bumerang, Duft- und Arkanumkerne werfen den Getroffenen 1,5 Sekunden um, ein weiterer Schlag weckt ihn. Sturmkerne wirbeln ihn ein Stück davon.
- **Magnethandschuhe wirken auf Mitspieler**, in Holodrum und als Cross-Item in Labrynna, mit oder ohne Friendly Fire: Je nach Polung ziehen sie den Mitspieler vor dir heran, auch über Löcher, oder stoßen ihn weg. Er landet wie beim Werfen immer auf festem Boden, und wer gezogen wird, kann mit A oder B abspringen. In Bosskämpfen, Läden und Szenen gesperrt.
- Im Boss-Rush ist beides gesperrt, im Versus-Rennen auch.

#### Behoben
- **Einfrieren mit Sturmkernen**: Wer mit Sturmkernen fliegen wollte, ohne in dieser Welt schon einen Kernbaum besucht zu haben, blieb für immer hängen. Jetzt setzt der Wind ihn wieder ab.

### v1.3.6 – Mehrphasen-Bosse im Multiplayer (2026-12-27)

Alle Mitspieler brauchen 1.3.6. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Behoben
- **Twinrova wurde unbesiegbar**: Nach Koume und Kotake zählt das Spiel fünf Kerntreffer, während Twinrova betäubt ist, nicht ihre Lebenspunkte. Das geteilte Boss-Leben kannte diesen Zähler nicht und belebte sie beim letzten Treffer wieder, danach hätte sie 255 weitere gebraucht. Jetzt sind diese Treffer das geteilte Leben: Jeder Treffer von jedem Spieler zählt, die Leiste sinkt bei allen, und der Wechsel zwischen Feuer und Eis verliert nichts.
- **Koume und Kotake** fallen jetzt auch bei dem, dessen Mitspieler den letzten Treffer landet. Vorher konnten sie bei ihm kampflos weiterfliegen.
- **Ramrock**: Seine vier Phasen haben jetzt eine gemeinsame Leiste, und Treffer aller Spieler zählen in jeder davon. Vorher konnte er mitten im Kampf unverwundbar werden.
- **Veran** als Spinne und als Biene teilt sich ein Leben, auch wenn sie sich bei jedem Spieler anders verwandelt.
- **Vire, Kopf-Thwomp, Gohma, Gleeok, Manhandla, Onox, Ganon und König Moblin**: Was ein Boss nach seinem letzten Lebenspunkt tut (zerfallen, fliehen, noch einmal aufstehen), stört die Verwaltung nicht mehr, und mehrere gleiche Teile werden nicht mehr verwechselt.
- **Treffer von mehreren Spielern gleichzeitig**: Der Treffer eines Mitspielers macht den Boss bei dir nur noch ganz kurz unempfindlich.

### v1.3.5 – Blasrohr wie im Original (2026-12-27)

Alle Mitspieler brauchen 1.3.5. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Behoben
- **Blasrohr in Holodrum, Zielen**: Solange die Taste gehalten wird, bleibt Link stehen, hält das Blasrohr sichtbar in der Hand und dreht sich mit Steuerkreuz oder Stick in alle acht Richtungen. Beim Loslassen schießt er. Bisher flog der Kern sofort und vom Blasrohr war nichts zu sehen.
- **Blasrohr in Holodrum, Abprallen**: Der Kern prallt gerade und schräg von Wänden, Blöcken und Klippen ab wie in Labrynna. Bei der dritten Berührung geht er auf. An offenen Bildschirmrändern verlässt er den Raum, auch das ist wie im Original. Büsche, brennbare Bäume und Fackeln trifft er direkt.
- **Kern-Wirkungen**: Glut-, Duft-, Pegasus-, Sturm- und Arkanumkerne wirken nach dem Abprallen wie gewohnt.

#### Neu
- **Kerne wählen**: Blasrohr und Schleuder verschossen in der jeweils anderen Welt immer die erste vorhandene Kernsorte. Jetzt wechselt ein weiterer Druck auf Z oder X im Welt-Inventar zur nächsten Sorte, nach der letzten wird das Item abgelegt.

### v1.3.4 – Bug Fixes (2026-12-27)

Alle Mitspieler brauchen 1.3.4. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Behoben
- **Zerstückelte Item-Icons in der oberen Leiste**: Wer nach einem Weltenwechsel das Item-Menü oder die Karte öffnete und wieder schloss, sah in den beiden Kästen nur noch Pixel-Splitter. Das Spiel lud beim Schließen falsche Bilddaten über die Icons. Dasselbe konnte passieren, nachdem ein Cross-Item benutzt wurde. Beides ist behoben, und Spielstände, die mit kaputten Icons gespeichert wurden, zeigen sie wieder richtig.
- **Mitspieler werfen, Löcher**: Über Abgründe, Lava und Wasser fliegt er ganz normal, auch noch über zwei Felder breite Löcher. Kommt er nicht hinüber, steht er sofort wieder auf dem letzten festen Boden davor und schwebt nicht mehr auf der Stelle.
- **Mitspieler werfen, Wände**: Alles Feste stoppt den Flug sofort: Mauern, Klippen, Blöcke. Der Geworfene fällt direkt davor senkrecht zu Boden, nie in die Wand oder halb darauf. Auch wer selbst abspringt, landet nicht mehr hinter einer Wand.

### v1.3.3 – Run-Auswahl und gekaufte Hinweise (2026-12-27)

Alle Mitspieler brauchen 1.3.3. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Neu
- **Alle Randomizer-Durchgänge zur Auswahl**: „Randomizer fortsetzen“ zeigt jetzt eine Liste aller begonnenen Durchgänge mit Modus, Seed, Essenzen, Checks, Spielzeit und Datum, den zuletzt gespielten zuerst. Auch ältere aus früheren Versionen stehen darin. Gibt es nur einen, geht es wie bisher sofort los.
- **Nichts geht mehr verloren**: Ein neues Spiel lässt die anderen Durchgänge unberührt in der Liste. Neben jedem Eintrag steht „Löschen“, mit einer Rückfrage davor.
- **Fortschritts-Hinweis kaufen (50 Rubine)**: im Pausemenü unter Items & Checkliste > Hinweise. Die Logik sucht nach allem, was bisher gefunden wurde, ein wichtiges Item heraus, das du jetzt schon holen kannst, und nennt den genauen Fundort, bei getauschten Dungeon-Eingängen auch den Eingang. Der Hinweis bleibt im Logbuch, im Koop bei allen. Gibt es nichts Neues, kostet es nichts. Im Race-Modus und im Daily Seed ist der Kauf gesperrt.

#### Behoben
- **Textbox im Breitbild 16:10**: Mit sechs Item-Tasten lagen die Item-Kästen über den ersten Buchstaben der Textbox, zum Beispiel bei den Feen im Feengehölz. In Gesprächen und Szenen machen sie jetzt Platz.
- **Feen im Feengehölz (Ages)**: Beim Versteckspiel sind sie im Breitbild nicht mehr am Bildrand zu sehen, während sie warten oder wegfliegen.
- **Item-Leiste nach dem Weltenwechsel**: Bilder, Farben und Zahlen werden nach jeder Reise vollständig neu geladen, bei eigenen Items und bei Cross-Items.
- **Cross-Items bei sechs Item-Tasten**: Ihre Kästen blieben leer. Jetzt zeigen sie Bild und Kernzahl.

### v1.3.2 – Tauschhaken in beiden Welten (2026-12-27)

Alle Mitspieler brauchen 1.3.2. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Koop
- **Tauschhaken auf Mitspieler auch in Holodrum**: Wer ihn dort als Cross-Item hat, tauscht mit einem getroffenen Mitspieler den Platz. Mit dem großen Tauschhaken zieht er ihn zu sich, auch über Abgründe und Wasser. Eine Wand hält den Haken auf, und niemand landet dort, wo er nicht stehen kann.
- **Schädel-Dungeon (Ages, Dungeon 4)**: Die Sperre aus 1.3.1 ist wieder weg. Beide Haken wirken auch dort auf Mitspieler, und Hochheben und Werfen geht dort wie überall.

### v1.3.1 – Bug Fixes (2026-12-27)

Alle Mitspieler brauchen 1.3.1. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Dungeons (beide Spiele, allein und im Koop)
- **Nicht mehr in Schlüsseltüren eingeklemmt**: Manche Türen sind nur auf einer Seite verschlossen, zum Beispiel über dem Zwischenboss im ersten Dungeon von Ages. Wer von der anderen Seite kam, stand im Türrahmen fest. Jetzt geht es immer wieder zurück in den Raum davor.
- **Aufschließen von innen**: Mit dem passenden Schlüssel öffnet sich die Tür auch aus dem Rahmen heraus, bei kleinen und großen Schlüsseln. Bisher ging das nur nach oben. Im Koop ist sie danach für alle offen.

#### Koop
- **Schädel-Dungeon (Ages, Dungeon 4)**: Tauschhaken und großer Tauschhaken wirken dort nicht mehr auf Mitspieler, weder zum Platztauschen noch zum Heranziehen. So bleibt niemand ohne eigenen Haken auf einer Plattform zurück. Gegner, Rautenblöcke und alles andere greifen beide Haken wie gewohnt.

### v1.3.0 – Mitspieler werfen (2026-12-27)

Alle Mitspieler brauchen 1.3.0. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Neu im Koop
- **Mitspieler hochheben und werfen**: Wer das Kraftarmband oder den Krafthandschuh ausgerüstet hat und direkt vor einem Mitspieler steht, hebt ihn mit der Armband-Taste hoch und trägt ihn über dem Kopf. Beim nächsten Druck auf A oder B fliegt er im Bogen nach vorn, genau so weit wie eine geworfene Bombe, mit dem Wurf-Ring entsprechend weiter. Mit gedrückter Richtungstaste geht es auch schräg.
- **Abspringen**: Der Getragene kommt jederzeit mit A oder B frei.
- **Sichere Landung**: Eine Wand hält ihn auf. Würde er in einem Abgrund, in Lava oder ohne Zoras Flossen im Wasser landen, kommt er auf dem letzten festen Boden davor herunter. Unterwegs kann ihn nichts treffen.
- **Wo es nicht geht**: bei Bossen und Zwischenbossen, im Boss-Rush, in Szenen, Läden und Seitenansichten, unter Wasser, in Multiworld und in Gegeneinander. Verlässt der Träger den Raum oder bricht die Verbindung ab, setzt er den anderen ab.

#### Behoben
- **Großer Tauschhaken**: Er zieht einen Mitspieler jetzt auch über Wasser. Bisher blieb der am Ufer hängen.

### v1.2.10 – Koop-Szenen und Item-Anzeige (2026-12-27)

Alle Mitspieler brauchen 1.2.10. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Koop-Randomizer
- **Story-Szenen nur einmal**: Hat ein Spieler eine Szene zu Ende gesehen, gilt sie sofort für alle verbundenen Mitspieler als gesehen. Dazu gehören der Maku-Baum und seine Botschaften vor den Dungeons, Nayrus Rettung, der Maku-Samen, König Zora, die Piraten, Moblins Festung und die Hexen. Wer später dazukommt oder gerade in der anderen Welt ist, bekommt sie nach.
- **Was dazugehört, kommt mit**: Bekommt Link in einer Szene etwas, das nicht im Randomizer steckt, etwa den Maku-Samen oder den Schlüssel des Goronen-Ältesten, haben es danach alle.
- **Was jeder selbst erlebt**: Tauschgeschäfte, Tiergefährten, Einkäufe und Geheimnisse bleiben getrennt. Boss-Auftritte merkt sich das Spiel nicht einzeln. Sie entfallen für alle, sobald der Boss besiegt ist.
- In Multiworld und Gegeneinander sieht weiterhin jeder seine eigenen Szenen.

#### Anzeige
- **Blasrohr und Schleuder aus der anderen Welt** zeigen jetzt neben dem Kern-Symbol, wie viele Kerne noch da sind.
- **Harfe der Zeiten und alle anderen Cross-Items ohne Kerne**: Neben ihnen steht nie ein Kern-Symbol oder eine Zahl.

### v1.2.9 – Bug Fixes (2026-12-27)

Alle Mitspieler brauchen 1.2.9. Spielstände, angefangene Durchgänge und Setup-Codes bleiben gültig.

#### Randomizer
- **Basis-Items bleiben in ihrer Welt**: Saatbeutel, Bomben, Flossen, Greifenfeder, Kraftarmband, Schaufel und einfacher Bumerang gelten nur noch dort, wo sie hingehören. Für beide Welten gelten sie nur mit `Gemeinsames Inventar`. Bisher standen Greifenfeder, Kraftarmband, Schaufel und einfacher Bumerang der anderen Welt auch im Cross-Menü.
- **Cross-Menü**: Es zeigt nur noch, was das jeweilige Spiel nicht kennt. In Holodrum sind das Harfe der Zeiten, Tauschhaken, Somaria-Stab und Blasrohr, in Labrynna Stab der Jahreszeiten, Magnethandschuhe, Schleuder, Greifenmantel und magischer Bumerang. Ist `Cross-Items nutzbar` aus, bleibt das Menü zu.
- **Logik**: Neue Seeds verlassen sich nicht mehr darauf, dass ein Basis-Item in beiden Welten hilft. Mit eingeschalteten Cross-Items verteilt derselbe Seed die Funde deshalb anders als in 1.2.8, auch beim Daily Seed. Schon begonnene Durchgänge mit Cross-Items behalten die alte Regel, damit sie lösbar bleiben.

#### Koop
- **Gleicher Ort nach dem Game Over**: Wer gemeinsam im selben Raum oder Dungeon ist, hat jetzt denselben, neuesten Wiederbelebungspunkt. Bisher hatte jeder seinen eigenen, und einer landete manchmal beim Maku-Baum. Wer allein woanders unterwegs ist, behält seinen eigenen Punkt. In Multiworld und Gegeneinander bleibt er getrennt.
- **Höhlen mit Treppe im Boden**: Im Koop merkt sich das Spiel auch diese Eingänge. Im Original fehlen sie.
- **Reise zwischen den Welten**: Nach einer Reise zu Vasu geht es nach einem Game Over vor seinem Laden weiter, nicht mehr dort, wo man in dieser Welt zuletzt war.

### v1.2.8 (2026-12-27)

Spielstände, Seeds, Setup-Codes und angefangene Durchgänge laufen unverändert weiter.

#### Musik
- **Aussetzer und Stottern behoben**: Der Tonpuffer lief auf Bildschirmen mit 60 Hz immer wieder leer, vor allem nach einem Weltwechsel, einer Pause oder einem kurzen Ruckler. Das war als Knacken, Stottern oder kurze Stille zu hören. Er füllt sich jetzt sofort wieder auf und bleibt gefüllt.
- **Musik-Shuffle**: Ein Stück aus den Seitenansicht-Höhlen besteht zum größten Teil aus Pausen. Landete es in einem Dungeon oder Dorf, klang es wie abgebrochene Musik. Es wird nicht mehr verteilt. Dadurch kann in einem laufenden Durchgang an einigen Orten ein anderes Lied spielen als bisher.

#### Sprache
- **Schalter `DE | EN`**: oben rechts im Start-Hub, im Setup und im Mehrspieler-Menü, dazu ganz oben in den Einstellungen. Mit der Maus anklicken oder im Start-Hub mit Tastatur und Controller ganz nach oben gehen. Alle Menüs wechseln sofort, und die Wahl bleibt gespeichert.
- **Erster Start**: Auf einem deutschen System sind die Menüs deutsch, auf jedem anderen englisch. Bisher folgten sie der Sprache des Spielstands.
- **Mehr auf Deutsch**: Einstellungen, Steuerung und die Seite mit den Spielständen gab es bisher nur auf Englisch.

#### Setup-Menü
- **Drei Reiter**: `Spiel & Lobby`, `Randomizer-Pool` und `Komfort & Regeln`, per Klick, mit Q/E, L/R oder den Pfeiltasten. Alle Optionen sind noch da.
- **Klarer, was zählt**: In den Modi Normal und Boss-Rush ist der Randomizer-Pool ausgegraut und als aus markiert.
- **Besser lesbar**: Der Hintergrund hinter den Optionen ist dunkler.

### v1.2.7 – Bug Fixes (2026-12-27)

Noch eine reine Fehlersuche, ohne neue Funktionen. Spielstände, Seeds und angefangene Durchgänge laufen unverändert weiter. Mit 1.2.6 kann man sich noch verbinden, die Korrekturen im Koop wirken aber nur bei dem, der 1.2.7 hat.

#### Koop und Multiworld
- **Gohma und Veran im Koop**: Besiegte ein Mitspieler Gohmas Schere oder Veran als Spinne, während sie dich gerade festhielt, ließ dich niemand mehr los und du hingst für immer fest. Jetzt lassen sie dich erst los und fallen dann.
- **Boss besiegt, während seine Szene noch läuft**: Wer später in den Bossraum kam und noch in der Szene vor dem Kampf stand (Plasmarine, Ramrock, Veran und andere), konnte sich nie wieder bewegen, wenn ein Mitspieler den Boss in diesem Moment besiegte. Der Boss fällt jetzt erst, wenn die Szene vorbei ist.
- **Boss-Rush zu dritt, zwei liegen am Boden**: Verlor der Dritte, der noch stand, kurz die Verbindung, war der Lauf für die anderen beiden sofort vorbei. Jetzt warten sie wie zu zweit bis zu 30 Sekunden auf ihn.
- **Sehr schnelles Wiederverbinden**: Wer binnen drei Sekunden nach einem Absturz oder Neustart zurückkam, konnte auf dem noch freien Platz eines anderen Spielers landen. Jetzt wartet er kurz auf seinen eigenen.

#### Figuren
- **Flackern beim Laufen**: Schatten-Link und alle anderen Figuren außer Link sprangen beim Hoch- und Runterlaufen bei jedem Schritt für ein Bild 8 Pixel zur Seite. Jetzt laufen sie in alle Richtungen ruhig.
- **Kurz unsichtbar**: Beim Hochheben, beim Öffnen des Menüs und wenn das Spiel kurz nachladen musste, verschwanden sie manchmal für ein bis zwei Bilder. Jetzt bleiben sie zu sehen.

#### Umgekehrtes Finale
- **Onox und du fallen gleichzeitig**: Mit einer Bösewicht-Figur zählte der Sieg, obwohl du im selben Augenblick gestorben warst. Die Szene mit Din brach ab, Onox war verschwunden, und das Ende von Seasons war nicht mehr zu erreichen. Jetzt geht dein Tod vor und der Kampf beginnt von vorn.

### v1.2.6 (2026-12-26)

Eine Verbesserung für den Boss-Rush zu zweit und zu dritt. Spielstände, Seeds und angefangene Durchgänge bleiben gültig. Mit 1.2.4 kann man sich noch verbinden, am besten haben aber alle 1.2.6. Die Nummer 1.2.5 gab es nicht.

- **Eigene Belohnungen für jeden**: Im Koop-Boss-Rush würfelt das Spiel die drei Podeste jetzt für jeden Spieler einzeln. Bisher sahen Spieler mit gleicher Ausrüstung dieselben drei Dinge.
- **Klarer Stand der Wahl**: Vor den Podesten steht „Wähle deine Belohnung (1/3 fertig)“, danach „Warte auf Mitspieler ...“ mit den Namen derer, die noch wählen. Der nächste Kampf beginnt wie bisher, wenn alle Verbundenen gewählt haben.
- Der Boss-Rush allein und alle anderen Modi sind unverändert.

### v1.2.4 – Bug Fixes (2026-12-26)

Alle Mitspieler brauchen 1.2.4. Spielstände, Seeds und angefangene Durchgänge laufen unverändert weiter. Neue Funktionen gibt es keine.

#### Abstürze und Speicher
- **Checkliste im normalen Spiel**: Beim Zählen der Fundorte las das Spiel über das Ende seiner Tabelle hinaus. Das konnte abstürzen, und die Zahlen stimmten nicht ganz.
- **Neues Spiel nach dem Hauptmenü**: Wer den Durchgang mit offenem Fund-Text oder beim Maku-Baum verließ und einen neuen begann, ließ das Spiel in schon freigegebenen Speicher schreiben.
- **Speicher wird zurückgegeben**: Jeder Gang ins Hauptmenü und jeder Neustart nach einem Game Over behielt den Arbeitsspeicher des alten Spiels.

#### Koop und Multiworld
- **Boss-Rush mit Koop-Seelenband**: Traf ein letzter Schlag erst ein, als der Boss schon besiegt war oder die Podeste dastanden, blieben alle mit 0 Herzen für immer liegen. Jetzt stirbt dort niemand mehr.
- **Koop-Seelenband zu dritt**: War jemand kurz im Hauptmenü oder ohne Verbindung, glich sich seine Leiste danach nicht mehr mit der des Hosts ab.
- **Türen und Schlüssel aus einem anderen Durchgang**: Was Mitspieler im alten Koop-Lauf öffneten, während du im Hauptmenü warst, konnte in deinem nächsten Spiel landen.

#### Kleineres
- **Boss-Rush**: Die Meldung über einen neuen Charakter lag über den Belohnungen. Sie kommt jetzt nach der Wahl.
- **Nayru und Din als Reise-NPC**: Nach einem Neustart über das Hauptmenü konnte ihre Animation aus dem falschen Spiel gelesen werden.

### v1.2.3 – Bug Fixes (2026-12-26)

Alle Mitspieler brauchen 1.2.3. Laufende Durchgänge und Seeds bleiben gültig. Ein angefangener Boss-Rush aus 1.2.1 oder 1.2.2 geht weiter, aber mit der neuen Regel bei einer Niederlage.

#### Boss-Rush
- **Game Over ist endgültig**: Wer ohne Trank besiegt wird, macht nicht mehr beim selben Boss weiter. Der Lauf endet, und eine Seite zeigt Kampf, Zeit, geschaffte Bosse und Ausrüstung. Von dort startet ein neuer Boss-Rush ab Kampf 1, ohne Titelbild und Dateiauswahl, oder es geht ins Hauptmenü.
- **Koop**: Wer besiegt ist, wartet in einer ruhigen Arena. Gewinnen die anderen den Kampf, ist er mit halben Herzen und den zwei Herzen für den Sieg wieder dabei. Sind alle besiegt, endet der Lauf für alle. Mit Koop-Seelenband endet er, sobald die gemeinsame Leiste leer ist. Einen neuen Lauf startet der Host, die anderen sind sofort dabei.
- **Verbindung weg**: Kämpft niemand mehr, weil die anderen die Verbindung verloren haben, wartet das Spiel 30 Sekunden auf sie.
- **Speichern und beenden** stellt keine Herzen mehr her: Es geht mit denen weiter, die Link beim Beenden hatte.
- Das Pausemenü sagt „Boss-Rush aufgeben“ statt „Race aufgeben“, und das beendet den Lauf.
- Meldungen verdecken den Text bei den Podesten nicht mehr. Rubine und Ringe lassen sich im Boss-Rush nicht mehr verschenken, weil jeder nur haben soll, was er gewählt hat.

#### Alle Modi
- **Koop-Seelenband**: Schaden konnte verloren gehen, wenn das Spiel gerade in diesem Bild ruckelte.
- **Freischaltbare Charaktere**: Ein besiegter Boss wurde aus demselben Grund manchmal nicht gezählt.
- **log.txt**: Im Hauptmenü kam ständig dieselbe überflüssige Zeile über den Mods-Ordner dazu.
- **Englische Texte**: Die Hinweise zum wahren Finale und die Meldungen beim Hinzufügen eines ROMs erschienen immer auf Deutsch.

### 1.2.2 (2026-12-25)

Verbesserungen am Boss-Rush. Laufende Durchgänge und Seeds bleiben gültig, auch ein angefangener Boss-Rush aus 1.2.1. Mit 1.2.1 lässt sich eine Verbindung aufbauen, am besten nehmen aber alle 1.2.2.

- **Belohnungen in Originalfarben**: Schwerter, Bomben, Bumerang und andere Items hatten auf den Podesten vertauschte Farben. Jetzt hat jedes Bild die Farbpalette aus dem Spiel, und jeder Ring sieht aus wie im Ring-Menü.
- **Direktere Steuerung**: Link zuckt nicht mehr, wenn er gegen ein Podest läuft. Ein Druck auf A davor geht nicht mehr verloren und bleibt auch nicht hängen. Ein Boss, der mitten in einem Angriff fällt, kann Link nicht mehr festhalten. In den nächsten Kampf nimmt Link keinen halben Schwerthieb und keinen erhobenen Schild mehr mit.
- **Somaria-Stab in Holodrum**: Nach jedem Schwung öffnete sich die Frage, ob Link in die andere Welt reisen will. Das ist behoben, auch im normalen Spiel.
- **Türen bleiben zu**: Im Kampf und bei den Podesten führt kein Weg mehr aus der Arena. Wer bei Mothula in ein Loch fällt, landet nicht mehr einen Stock tiefer, sondern steht wieder in der Arena.
- **Automatisch weiter**: Nach der Wahl spielt etwa eine Sekunde lang die Fanfare, dann geht es direkt in die nächste Arena. Im Koop beginnt das, sobald alle gewählt haben. Dazwischen steht da, was du genommen hast und welcher Boss als Nächstes kommt.

### 1.2.1 (2026-12-25)

Alle Mitspieler brauchen 1.2.1. Laufende Durchgänge und Seeds bleiben gültig. Ein Boss-Rush aus 1.2.0 läuft nach den alten Regeln zu Ende.

#### Der Boss-Rush ist jetzt ein Roguelike
- **Start**: 5 Herzen, Schwert und Schild Lvl 1, Greifenfeder, Kraftarmband, Bomben und Samenbeutel mit Glut- und Pegasus-Kernen.
- **Vier Akte, 19 Kämpfe**, von leicht nach schwer:
  1. Aquamentus, Dodongo, Mothula, Pumpkin Head, Head Thwomp
  2. Shadow Hag, Eyesoar, Smog, Gohma, Digdogger
  3. Manhandla, Gleeok, Medusa Head, Octogon, Plasmarine, Ramrock
  4. Veran, Onox, Twinrova und Ganon
- **Nach jedem Sieg** kommen 2 Herzen zurück statt aller. Wer fällt, versucht denselben Kampf noch einmal, mit so vielen Herzen wie zu Beginn, mindestens der Hälfte.
- **Drei Podeste** mit sichtbaren Belohnungen. Davor stehen zeigt Name und Wirkung, A nimmt sie:
  - Links: Herzcontainer, volle Heilung mit Trank, ab Akt 2 die Blaue Tunika (halber Schaden).
  - Mitte: Schwert-Upgrade (Lvl 3 ab Akt 3), Bomben-Upgrade, Schleuder / Samenblaster, ab Akt 2 die Rote Tunika (doppelter Schaden).
  - Rechts: Greifenmantel, Magischer Bumerang, Somaria-Stab oder ein fertig geschätzter Kampf-Ring.
- **Im Koop** wählt jeder für sich eine der Belohnungen. Der nächste Kampf beginnt, wenn alle gewählt haben. Wer später dazukommt, holt seine Wahl nach.
- **Leihgaben**: Tauschhaken, Magnethandschuhe und andere Items, ohne die ein Boss nicht zu schlagen ist, liegen für diesen Kampf in der Hand.
- Alles Gewählte gilt in beiden Welten. Der Greifenmantel, der Bumerang und der Somaria-Stab stehen in der anderen Welt rechts neben dem Item-Menü.
- Die Abschluss-Statistik zeigt, womit du am Ende ausgerüstet warst.

### 1.2.0 (2026-12-25)

Alle Mitspieler brauchen 1.2.0. Mit älteren Versionen lässt sich keine Verbindung aufbauen. Laufende Durchgänge und Seeds bleiben gültig und unverändert.

#### Neu: Daily Seed und Boss-Rush
- **Daily Seed (Heute)** im Hub: Seed und Regeln kommen aus dem Datum des Computers. Am selben Tag spielen damit alle dasselbe, allein und auf Zeit.
- **Boss-Rush** im Setup: die 16 Dungeon-Bosse aus Ages und Seasons, dazu Veran, Onox, Twinrova und Ganon, einer nach dem anderen. Link ist gut ausgerüstet und wird vor jedem
  Kampf geheilt. Allein, zu zweit oder zu dritt mit gemeinsamem Bossleben. Wer fällt, beginnt beim selben Boss neu, die Uhr läuft weiter.

#### Neu: vier Regeln im Setup
- **Hero-Mode**: keine Herzen aus Gras, Krügen und von Gegnern, Herz-Ringe und gekaufte Herzen heilen nicht, doppelter Schaden. Nur Feen und Tränke helfen.
- **Koop-Seelenband**: eine Lebensleiste für alle, die verbunden sind. Treffer, Heilung und Herzteile gelten für alle.
- **Chaos-Truhen**: Etwa jede 10. bis 15. Truhe löst etwas aus: Rubinregen, Fee, Windeseile, verkehrte Steuerung für 8 Sekunden, zwei Flattermänner oder eine Reise in die andere Welt.
- **Musik-Shuffle**: mischt die Musik beider Spiele. Der Seed bestimmt, was wo spielt.

#### Neu: Erfolge, Ringe, Setup-Code, Statistik
- 22 **Erfolge** im Hub und im Pausemenü. Sechs öffnen Tunika-Farben für Link: Gold, Schwarz, Violett, Weiß, Rosa und Türkis. Die Erfolge von RetroAchievements heißen im Menü jetzt
  "RetroAchievements".
- **Ringe** im Pausemenü: gefundene Ringe schätzen lassen (20 Rubine wie bei Vasu), in die Ring-Box legen und anlegen.
- **Code kopieren** und **Code einfügen** im Setup: Seed, Modus und alle Schalter als kurzer Text (`ORC12-...`).
- **Abschluss-Statistik** nach dem letzten Boss mit Zeit, Fundorten, Toden, Funden der Mitspieler und Setup-Code, auch als `summary.txt` im Ordner des Durchgangs.

#### Behoben
- Wer einen Durchgang "Gegeneinander" fortsetzen wollte oder diesen Modus im Setup ansah, konnte Zeichensalat statt Text sehen, im schlimmsten Fall einen Absturz (seit 1.1.0).
- Schaden, Gegner-Tempo und Boss-Schalter gehören jetzt zum Durchgang. Vorher galt beim Weiterspielen, was zuletzt im Setup stand.

#### Sonstiges
- Die `README.md` endet mit einer FAQ und Ersten Hilfe auf Deutsch und Englisch.

### 1.1.0 (2026-12-25)

Alle Mitspieler brauchen 1.1.0. Mit älteren Versionen lässt sich keine Verbindung aufbauen. Laufende Durchgänge und Seeds bleiben gültig und unverändert.

#### Neu: Tauschquest & freie Herzteile mischen
- Beide Tauschketten sind im Pool: in Ages von der Poe-Uhr bis zum Zerbrochenen Schwert, in Seasons vom Cuccodex bis zum Grammofon, dazu das Edelschwert bei Patch und in
  den Verlorenen Wäldern. Jede Station will ihr Ding sehen und gibt einen gemischten Fund her, mit dem richtigen Bild.
- Getauschtes geht nicht verloren. Wer mehrere Tauschdinge hat, muss nichts umschalten: Jede Station erkennt ihres.
- 16 freie Herzteile auf der Oberwelt, in Höhlen und in einer Truhe sind Fundorte. Zusammen sind es 42 mehr, höchstens 359.
- Der Tracker hat eine eigene Seite "Tausch".

#### Neu: Essenz-Ziel
- Wie viele Essenzen das Finale öffnen, ist einstellbar: Standard (8 pro Welt), 1 bis 8 pro Welt, 1 bis 16 aus beiden Welten zusammen, oder zufällig. Dann lost der Seed 4 bis 14
  aus beiden Welten aus.
- Der Maku-Baum nennt die Zahl und wie viele du hast. Sie steht auch im Tracker und in der `spoiler.txt`.

#### Neu: Race-Modus und "Gegeneinander"
- Stoppuhr `HH:MM:SS.z` im Bild und im Pausemenü, vom ersten Schritt bis zum letzten Treffer gegen Ganon. Darunter steht ein Seed-Code zum Vergleichen.
- Gesperrt sind `spoiler.txt`, Save-States, F5-Sprung, Notfall-Warp, Vorspulen, Cheats und Mods, die das Spiel ändern. "Race aufgeben" im Pausemenü hebt die Sperren auf.
- Neuer Modus "Gegeneinander": Jeder spielt denselben Seed für sich. Am Ende sehen alle die Rangliste mit Platz und Zeit. Im Koop kommen alle gemeinsam ins Ziel.

#### Mods
- `MODDING.md` gibt es jetzt auch auf Deutsch, mit allen Hooks und Funktionen, dem Schalter im Hub und klaren Regeln für Mehrspieler und Race.
- Ein kleines Beispiel, `example-hello`, liegt ausgeschaltet im Mods-Ordner.

#### Sonstiges
- Im Randomizer gibt es zu jedem Zeitportal der Oberwelt von Labrynna auch den Weg zurück, wenn die Harfe fehlt.
- Lange Erklärungen im Setup überdecken die Zeilen darunter nicht mehr.

### 1.0.1 (2026-12-24)

#### Behoben: tote Zeitportale im Randomizer (Ages)
- **Der Weg zum Maku-Pfad der Vergangenheit ging verloren**: Sobald der Maku-Baum gerettet war, erlosch das Portal neben Lynna-Stadt. Wer keine Harfe hatte, kam nicht
  mehr in die Vergangenheit. Das Portal zurück unter dem Maku-Baum erlosch ebenso mit dem Saatbeutel.
- Im Randomizer sind jetzt **alle Zeitportale der Oberwelt dauerhaft aktiv**, auch ohne Harfe und unabhängig von der Geschichte. Liegt ein Portal noch unter einem Busch oder
  Stein, muss es weiterhin freigelegt werden.
- Der **Eingang zum Maku-Pfad** ist in beiden Zeiten immer offen. In der Vergangenheit braucht es dafür keine Schaufel mehr, und das Portal zurück steht dort von Anfang an.
- Wer aus einem Portal kommt, muss erst einen Schritt daneben gehen, bevor es ihn wieder mitnimmt.

#### Sonstiges
- Das gilt sofort auch für laufende Spielstände, sobald man den Bildschirm betritt. Fundorte und Seeds bleiben gleich.

### 1.0.0 (2026-12-23)

Die erste fertige Version. Sie ist neuer als alle `1.x-beta`. Behoben sind die Fehler aus einem großen Prüflauf über alle Modi.

#### Behoben: Sackgassen im Randomizer
- **Ages, Crescent-Insel**: Mit Start-Schwert "Aus" war das Schwert nach dem Diebstahl der Tokays für immer weg (seit 1.4.3). Feder und Kraftarmband gab es, wie im
  Original, nur gegen Arkanum- und Duft-Kerne zurück, die im Randomizer fehlen können. Im Randomizer stehlen die Tokays jetzt nichts mehr.
- **Seasons, Subrosia**: Die Seltsamen Brüder vergraben die gestohlene Greifenfeder, und die Schaufel konnte dort liegen, wo nur die Feder hinführt. Sie kommt jetzt von selbst zurück.
- **Nichts Gefundenes geht verloren**: Auch was beim Tausch im Tokay-Laden oder an einen Raubschleim verloren geht, kommt zurück. Das gilt auch für
  laufende Durchgänge, in denen schon etwas gestohlen wurde.
- Tokays verschenken keine Dinge mehr, die eigentlich unter den Funden liegen.

#### Behoben: Mehrspieler
- **Koop blieb stehen**: War ein Spieler lange in der anderen Welt oder im Pausemenü, lief die Warteschlange der Ereignisse voll. Dann kamen bei allen keine Funde,
  Türen und Bosstreffer mehr an.
- Ein Geschenk (Rubine, Ring) konnte nach einem Verbindungsabbruch doppelt ankommen, und viele Geschenke auf einmal gingen verloren.
- Gemeinsame Bosse: Steht ein Boss mit neuer Lebensleiste wieder auf, zählen die Treffer des schnelleren Spielers jetzt auch beim langsameren.
- Nach einer langen Trennung kommen die Funde sofort an, statt einzeln alle paar Sekunden. Angesagt wird dann nur, was einen Weg öffnet.

#### Behoben: Reise und Anzeige
- Wer bei der ersten Reise in die andere Welt nach "Ja" noch eine Taste drückte, blieb in der Spielstand-Auswahl hängen. Die Auswahl blitzt auch nicht mehr auf.
- Einblendungen wie "Mia ist da" verdeckten in Textboxen die Antworten "Ja" und "Nein". Sie stehen dann jetzt oben.
- Verschwand ein Gegner mitten im Tausch mit dem Tauschhaken (Holodrum), blieb Link in der Luft hängen.
- Meldungen wie "Saved to slot 1" oder "Sound off" gibt es jetzt auf Deutsch, "Controller getrennt" auch auf Englisch.

#### Sonst
- Laufende Durchgänge gehen weiter, Seeds ergeben dieselben Welten wie in 1.4.5. Alle Mitspieler brauchen 1.0.0.

### 1.4.5-beta (2026-12-23)
- **Größeres Item-Menü**: Im Breitbild geht das Item-Menü nach rechts weiter, und dort stehen die Cross-Items der anderen Welt immer sichtbar. Der Cursor
  läuft über den rechten Rand einfach hinüber und mit Links zurück, A und B legen die Dinge in die Hand. L/R (Q/E) springt direkt hin. Ohne Breitbild fehlt
  der Platz, dort bleibt es beim Umschalten.
- **Neuer Schalter "Gemeinsames Inventar"** im Randomizer-Setup: Saatbeutel, Bomben, Flossen, Greifenfeder, Kraftarmband, Schaufel und Bumerang findest
  du einmal für beide Welten. Ein zweiter Fund ist die bessere Stufe, überzählige sind Rubine. Samen und Bomben zählt jede Welt für sich.
  Schwert, Schlüssel, Lieder und Jahreszeiten bleiben bei ihrer Welt. Die Logik rechnet damit. Ab Werk ist er aus.
- Alle Mitspieler brauchen 1.4.5.

### 1.4.4-beta (2026-12-23)
- **Echte Schwertlos-Logik** bei Start-Schwert "Aus": Der Randomizer verlangt das Schwert nur noch, wo es wirklich nötig ist. Sonst zählen auch andere Dinge:
  - Büsche: Glut-Kerne, Bomben, Kraftarmband, Tausch-Haken und der magische Bumerang.
  - Normale Gegner: Glut-Kerne (mit Saatbeutel), Bomben und der Somaria-Stab. Schalter und Hebel zusätzlich mit jedem Bumerang.
  - Bosse, soweit sie ohne Klinge zu besiegen sind, mit genau dem, was sie verlangen.
- In Ages ist der Bauarbeiter im Schwarzen Turm (Schaufel) von Anfang an erreichbar, die Truhe in Lynna-Stadt mit Glut-Kernen, die Höhlen im Deku-Wald
  mit dem Kraftarmband (die westliche zusätzlich mit Greifenfeder oder Glut-Kernen). In Seasons gehen die beiden Truhen in Horon-Dorf mit Bomben
  beziehungsweise mit Kraftarmband oder magischem Bumerang.
- **Vasu füllt auf**: Wer ohne Schwert mit weniger als 10 Glut-Kernen oder Bomben in seinen Laden kommt, bekommt welche. So kann nichts ausgehen, was der Weg braucht.
- Laufende Durchgänge behalten ihre Regeln. Alle Mitspieler brauchen 1.4.4.

### 1.4.3-beta (2026-12-23)
- **Start-Schwert "Aus" gilt jetzt auch in Oracle of Ages**: Link beginnt in beiden Welten ohne Schwert, mit und ohne Intro. Beide ersten Schwerter liegen
  im Randomizer-Pool. Mit Intro hat Impa kein Schwert für dich, und der eine Busch zwischen ihrem Wald und Lynna-Stadt fehlt, damit du weiterkommst. Bisher bekam Link in Ages immer eins, und in Seasons lag das erste stets in seiner alten Truhe.
- **Logik ohne Schwert**: Alles, was hinter Büschen, Gegnern oder Schaltern liegt, wartet auf das Schwert der jeweiligen Welt. Ohne Schwert sind in Seasons
  der Bürgermeister von Horon und zwei Truhen in der Höhle des Helden erreichbar; dort oder bei einem Mitspieler beginnt der Weg.
- **Eigene Figur bleibt sichtbar**: Beim Weltenwechsel kamen alle Mitspieler auf demselben Punkt an, und die Figur des anderen lag über der eigenen. Jetzt
  kommt jeder auf seinem eigenen Platz an, und die eigene Figur liegt vorn.
- Laufende Durchgänge behalten ihre alten Regeln. Alle Mitspieler brauchen 1.4.3.

### 1.4.2-beta (2026-12-23)
- Einer der geheimen Charaktere ist entfernt, weil er in Links Größe zu verpixelt aussah. Es gibt jetzt vier. Was sonst freigeschaltet ist, bleibt; wer ihn
  gewählt hatte, spielt wieder als Link.
- Mitspieler mit einer älteren Version können nicht mehr beitreten: Alle brauchen 1.4.2.

### 1.4.1-beta (2026-12-23)
- **Boss-Lebensleiste anzeigen** (An/Aus) im Setup, vom Host für alle. Die Leiste erscheint jetzt bei jedem Bosskampf, auch allein, und nicht mehr nur im
  gemeinsamen. Während einer Textbox ist sie ausgeblendet. Smog und Dodongo haben keine Lebenspunkte und deshalb keine Leiste.

### 1.4.0-beta (2026-12-23)

#### Neu
- **Finale andersherum**: Wer eine der freigeschalteten Figuren spielt, trifft im letzten Kampf nicht auf den gewohnten Gegner. Der Abspann und alles, was
  danach kommt, folgen wie sonst.
- **Banner beim Freischalten**: Gleich nach dem Sieg erscheint die neue Figur mit Fanfare im Spiel, in dessen Sprache (DE/EN/FR/ES/IT). Sie ist
  im selben Moment gespeichert.

#### Geändert
- **Gesperrte Charaktere heißen `???`** und zeigen nur ihre Silhouette und einen rätselhaften Hinweis.
- Zwei der geheimen Charaktere waren größer als Türen und Figuren. Sie sind jetzt so groß wie Link (16×16 Pixel) und stehen auf demselben Punkt.

### 1.3.0-beta (2026-12-23)

#### Neu
- **Charakter-Auswahl** im Hub, in der Lobby und unter Pause > Mehrspieler, mit animierter Vorschau. Sofort spielbar: Link, Nayru, Din, Farore,
  Prinzessin Zelda und Impa. Nur das Aussehen ändert sich, und alle Mitspieler sehen es.
- **Zum Freischalten**, dauerhaft für alle Spielstände: fünf geheime Charaktere. Bis dahin zeigt die Vorschau eine Silhouette und was zu tun ist.
- **Mods im Hub**: „Mods (X aktiv)“ zeigt die Mods, schaltet sie ein und aus und öffnet den `mods/`-Ordner.
- Dieses Änderungsprotokoll.

#### Geändert
- **Welt-Inventar auf `Q`/`E`** statt `Q`/`W`, damit `W` frei ist. Das Banner nennt die Tasten des zuletzt benutzten Geräts: `[Q/E]` oder `[L/R]`.
- Die Vorgabe für das rechte Schultertasten-Item bei sechs Item-Tasten ist auf der Tastatur ebenfalls `E`.

#### Behoben
- Cross-Items haben im Inventar und in der Item-Leiste die Bilder und Farben ihres eigenen Spiels. Vorher waren Umrisse und helle Flächen vertauscht.
  Die Harfe ist blau wie bei der Melodie der Zeiten.
- Im Tracker stimmen die Farben derselben Bilder jetzt auch.

### 1.2.0-beta (2026-12-23)
- **Welt-Inventar** auf der normalen Inventarseite statt in einem eigenen Fenster.
- **Harfe der Zeiten und Stab der Jahreszeiten** bringen Link aus der jeweils anderen Welt nach Labrynna und Holodrum.
- **Nayru in Lynna-Stadt der Vergangenheit** als weiterer Reisepunkt nach Holodrum.
- **Begleiter-Flöten**: auf Wunsch drei einzelne Flöten für Ricky, Dimitri und Moosh im Pool, Wechsel mit `Select`.
- **Logik**: Im ersten Dungeon von Ages konnte ein Seed in seltenen Fällen festhängen.

### 1.1.0-beta (2026-12-23)
- **Cross-Items**: Tauschhaken, Somaria-Stab und Blasrohr in Holodrum; Magnethandschuhe, Schleuder, Greifenmantel und Bumerang in Labrynna.
- **Shared Boss HP**: ein gemeinsamer Lebensbalken für alle im Bossraum, 1,75-fach zu zweit, 2,5-fach zu dritt.
- **Eulen-Hinweise**: Eulenstatuen verraten, wo wichtige Funde liegen, gesammelt im Hinweis-Logbuch für alle.
- **Item- und Dungeon-Tracker** mit Kacheln, Stufen und Fortschritt; Erklärungen zu jeder Option im Setup.

### 1.0.0-beta
Die erste Fassung zum Weitergeben, mit allem, was bis dahin entstanden war:

#### Zusammen spielen
- **Koop für bis zu 3 Spieler** im Heimnetz und übers Internet, jeder mit eigener Farbe, eigenem Namen und eigenem Bild, auch zwischen Windows und Linux.
- **Online ohne Portfreigabe**: UDP Hole Punching über einen Lobby-Code, UPnP als zweiter Weg, Antwort-Code als Rückfall.
- Gemeinsame Truhen, Türen, Schalter und Ereignisse; Mitspieler auf Welt- und Dungeonkarte; Rufen (Ping); Rubine und Ringe verschenken;
  Tauschhaken und Enterhaken zwischen Mitspielern.
- Lobby mit Bereit-Status, Gegner-Schaden und Gegner-Tempo einstellbar.

#### Zwei Welten, ein Abenteuer
- **Crossworld**: Oracle of Ages und Oracle of Seasons laufen zusammen. Nayru und Din in Vasus Laden (oder `F5`) bringen Link in die andere Welt, und
  Items, Ringe und Rubine reisen mit.
- **Wahres Finale** mit Twinrova und Ganon, sobald beide Endbosse besiegt sind, ohne Passwort.

#### Randomizer
- **Solo, Koop und Multiworld** über beide Spiele: Truhen, Geschenke, Läden und Preise, Boss-Drops, Essenzen, Gasha-Nüsse, Dungeon-Eingänge und Endbosse.
- **Keysanity**: kleine Schlüssel, Boss-Schlüssel, Karten und Kompasse aller 16 Dungeons im Pool.
- Seeds, Schnellauswahl, Spoiler-Datei, Start-Schwert und Intro-Skip.

#### Komfort
- Start-Hub mit Maus-, Tastatur- und Controller-Bedienung, Breitbild, Notfall-Warp, automatische Sicherung des vorherigen Laufs, Programme für Windows und Linux.

---

## English

Everybody in a game needs the same version. Saves are kept when you update. New randomizer options and corrections of the logic count for
runs started after the update; runs begun before stay as they are.

### v1.4.4 – Bug hunt (2027-01-02)

No new features. 1.4.4, 1.4.3 and 1.4.2 can play together. Saves, runs already begun and setup codes stay valid.

#### Fixed
- **Crash in the fight against Onox the dragon**: the game stopped when his claws lost all their health. Swords bounce off them, but by the original's own code seeds and animal companions can harm them. Now the claws always hold.
- **Blue-grey bars beside the picture**: since 1.4.3 the margins took the last colour of a menu once one had been opened. They are black again.
- **Rows too narrow in the menus**: in narrow windows (4:3 and smaller) long names stuck out of their rows, such as "Open router port", the code buttons, the question before a run is deleted and long titles in the info box. They are set smaller or wrapped now.
- **Small windows**: the pause menu takes the whole window when the picture is too small for it. The settings pages no longer reach beyond the edge.
- When he was unlocked, Shadow Link was called by his German name in every language.
- In the tracker the seedling above the frame was cut off at the top, and in some formats the last line lay too close to the edge.

### v1.4.3 – New clothes for all menus (2026-12-29)

Nothing changes in the game or on the network: 1.4.3 and 1.4.2 can play together. Saves, runs already begun and setup codes stay valid.

#### Changed
- **All menus look as if they belonged to the game**: start hub, setup, pause menu, tracker, rings, achievements, settings, messages and the statistics at the end. Forest green, dark wood and parchment take the place of the dark blue-grey, and each page has a double gold frame with pixel ornaments in its corners.
- Tabs are plaques with a gold edge, the open one is a golden bookmark. A small golden arrow stands beside what is chosen.
- In the tracker what was found lies on parchment, what is missing on dark wood. The progress bar has a gold frame with a gem at each end.
- New typefaces: Almendra for headings, Alegreya Sans for everything else.
- Names that do not fit their row are set smaller instead of being cut off.
- German texts: a wrong place name and several English words were put right, and the cheats and some settings were still in English.

#### Fixed
- The line at the bottom of the tracker always keeps its distance from the edge.
- In narrow windows (4:3) the buttons of the head line ran into each other.

### v1.4.2 – Seed trees, entrances and hints to rely on (2026-12-29)

All players need 1.4.2. Saves, runs already begun and setup codes stay valid.

#### New
- **Tab "Entrances"** under pause > Items & checklist: all 16 dungeon entrances with their region. With the entrances mixed each reads `???` until somebody goes in. Then it shows the dungeon behind it, with keys, boss key and essence. That is kept, and in co-op everybody hears of it at once. In runs already begun the dungeons visited before are filled in.
- Each entry of the hint log says whether it is within reach yet.

#### Changed
- **Seed trees always bear in the randomizer**: all trees of both worlds are grown from the beginning and full whenever one comes to their screen. Before, those of Holodrum bore only in their own season, after a harvest one had to visit eight other screens, and the tree of Crescent Island was missing until it was planted.
- **Owls name something within reach**: each owl used to draw a fixed thing from the seed, whether one could get there or not, and told only the area. Now, like the hint that is bought, it names the next thing that brings you on and that you can get as things are, and exactly where it lies. Once that is found it knows the next one.
- **The bought hint counts more strictly**: only what was really taken. Essences and other things that are not mixed used to count as soon as one could get there. What is in the log already is not sold again. When only a finished dungeon opens the way, the hint says so.

#### Fixed
- In `spoiler.txt` long names of places ran into the name of the thing.

### v1.4.1 – Final Release (2026-12-28)

The last big release planned here: no new features, only fixes and checks. All players need 1.4.1. Saves, runs already begun and setup codes stay valid.

#### Fixed
- **Switching friendly fire off counts at once**: when the host does so during the game, stunned players get up, knockback and whirling end on firm ground, and blows still on their way no longer count. Before, a stun ran its course, and a knockout shortly after could still cost rupees. Rupees that already lie on the ground stay there and can be picked up.
- **No late blow after the menu**: whoever was hit while his pause menu was open felt it on closing it. Such blows are forgotten now.
- **Picking up rupees while the other one is in his menu**: one had to wait until he closed it and could lose them over that. Now it works at once.
- **The switch stays the same for all**: the host passes it on regularly, so everybody agrees after a short loss of connection.
- Whoever still has an older version is told so clearly when he joins.

#### Other
- The guide for developers in DEVELOPMENT.md now describes this repository, from the download to the first build of one's own.

### v1.4.0 – Friendly fire and Magnet Gloves (2026-12-27)

All players need 1.4.0. Saves, runs already begun and setup codes stay valid.

#### New
- **Switch "Friendly fire / PvP"**: in the setup under "Comfort & rules" and under pause → multiplayer (F6). Only the host switches it, at any time during the game, and everybody is told at once. It is off unless switched on.
- **Weapons hit other players** in the same room: sword, spin attack, bombs, Ember Seeds and the Cane of Somaria cost hearts, with knockback and a short time of safety. The shield stops light hits from the front.
- **Rupees fall out**: 1 to 10 of one's own with hard hits (bomb, spin attack, Master Sword), 10 to 30 with a knockout, never more than one has. They lie there for 15 seconds, and anybody in the room can pick them up.
- **Stunning and blowing away**: boomerang, Scent and Mystery Seeds knock a player down for 1.5 seconds, and another blow wakes him. Gale Seeds whirl him some way off.
- **Magnet Gloves work on players**, in Holodrum and as a cross item in Labrynna, with friendly fire or without: by their polarity they pull the player in front of you, over gaps too, or push him away. As with throwing he always lands on firm ground, and whoever is pulled can jump off with A or B. Closed in boss fights, shops and scenes.
- Both are closed in the boss rush, and in the versus race.

#### Fixed
- **Freeze with Gale Seeds**: whoever wanted to fly with them without having visited a seed tree of that world yet got stuck for ever. Now the wind sets him down again.

### v1.3.6 – Bosses with several phases in multiplayer (2026-12-27)

All players need 1.3.6. Saves, runs already begun and setup codes stay valid.

#### Fixed
- **Twinrova could not be beaten**: After Koume and Kotake the game counts five seeds that hit Twinrova while she is stunned, not her health. The shared boss life did not know about that count and brought her back with the last one, after which she would have needed 255 more. Those hits now are the shared life: every hit by every player counts, the bar goes down for all, and nothing is lost when she changes between fire and ice.
- **Koume and Kotake** now also fall for the player whose friend lands the last hit. Until now they could fly on there without a fight.
- **Ramrock**: His four phases now have one bar, and hits by all players count in each. Until now he could become invulnerable in the middle of the fight.
- **Veran** as a spider and as a bee shares one life, even when she takes another form in each player's game.
- **Vire, Head Thwomp, Gohma, Gleeok, Manhandla, Onox, Ganon and King Moblin**: What a boss does after its last health (come apart, flee, get up once more) no longer confuses the shared life, and several parts of the same kind are no longer mixed up.
- **Hits by several players at once**: A friend's hit now makes the boss immune in your game only for a moment.

### v1.3.5 – Seed Shooter as in the original (2026-12-27)

All players need 1.3.5. Saves, runs already begun and setup codes stay valid.

#### Fixed
- **Seed Shooter in Holodrum, aiming**: While its button is held Link stands still, holds the shooter where you can see it and turns with the d-pad or stick to all eight directions. He shoots when you let go. Until now the seed flew at once and the shooter was not shown at all.
- **Seed Shooter in Holodrum, bouncing**: Seeds bounce off walls, blocks and cliffs, straight and at an angle, as in Labrynna. On the third contact they go off. At an open edge of the screen they leave the room, which is also as in the original. Bushes, trees that burn and torches are hit directly.
- **What seeds do**: Ember, Scent, Pegasus, Gale and Mystery Seeds work as usual after bouncing.

#### New
- **Choosing seeds**: In the other world the Seed Shooter and the Slingshot always shot the first kind of seed you had. Now another press of Z or X in the world inventory takes the next kind; after the last one the item is put away.

### v1.3.4 – Bug Fixes (2026-12-27)

All players need 1.3.4. Saves, runs already begun and setup codes stay valid.

#### Fixed
- **Shredded item icons in the bar at the top**: After changing worlds, opening and closing the item menu or the map left only splinters of pixels in the two boxes. On closing, the game loaded wrong picture data over the icons. The same could happen after using a cross item. Both are fixed, and saves made with broken icons show them properly again.
- **Throwing players, holes**: A thrown player flies over pits, lava and water as usual, and still makes it over holes two tiles wide. When he does not get across he is at once back on the last firm ground before it and no longer hovers on the spot.
- **Throwing players, walls**: Anything solid stops the flight at once: walls, cliffs, blocks. He drops straight down right in front of it, never into the wall or half onto it. Whoever jumps off by himself no longer lands behind a wall either.

### v1.3.3 – Choose Your Run and Buy Hints (2026-12-27)

All players need 1.3.3. Saves, runs already begun and setup codes stay valid.

#### New
- **All randomizer runs to choose from**: "Continue randomizer" now lists every run you have begun, with mode, seed, essences, checks, time played and date, the one played last first. Older ones from earlier versions are in it, too. With only one it starts at once, as before.
- **Nothing gets lost**: A new game leaves the other runs untouched in the list. Beside each is "Delete", which asks first.
- **Buy a progress hint (50 rupees)**: in the pause menu under Items & checklist > Hints. From everything found so far the logic picks something important that you can get right now and names the exact place, with the entrance when the dungeon entrances are mixed. The hint stays in the log, in co-op for everybody. When there is nothing new it costs nothing. In race mode and with a daily seed none are sold.

#### Fixed
- **Text box in 16:10 widescreen**: With six item buttons the item boxes lay over the first letters of the text box, for example with the fairies in the Fairies' Woods. They now make room in conversations and scenes.
- **Fairies in the Fairies' Woods (Ages)**: During hide and seek they no longer show at the edge of the widescreen picture while they wait or fly off.
- **Item bar after changing worlds**: Pictures, colours and numbers are loaded anew after every trip, for the world's own items and for cross items.
- **Cross items with six item buttons**: Their boxes stayed empty. Now they show the picture and how many seeds are left.

### v1.3.2 – Switch Hook in Both Worlds (2026-12-27)

All players need 1.3.2. Saves, runs already begun and setup codes stay valid.

#### Co-op
- **Switch Hook on other players in Holodrum, too**: Whoever has it there as a cross item changes places with the player he hits. The Long Hook pulls him over, across pits and water as well. A wall stops the hook, and nobody ends up where he cannot stand.
- **Skull Dungeon (Ages, dungeon 4)**: The restriction from 1.3.1 is gone again. Both hooks work on other players there, and lifting and throwing works as everywhere.

### v1.3.1 – Bug Fixes (2026-12-27)

All players need 1.3.1. Saves, runs already begun and setup codes stay valid.

#### Dungeons (both games, alone and in co-op)
- **No longer walled in by locked doors**: Some doors are locked on one side only, such as the one above the mini-boss in the first dungeon of Ages. Whoever came from the other side was stuck in the door frame. Now there is always a way back to the room before.
- **Unlocking from inside**: With the right key the door also opens from inside its frame, for small keys and boss keys. Until now that only worked upwards. In co-op it is then open for everybody.

#### Co-op
- **Skull Dungeon (Ages, dungeon 4)**: The Switch Hook and the Long Hook no longer affect other players there, neither to change places nor to pull them over. So nobody without a hook of his own is left behind on a platform. Enemies, diamond blocks and everything else can be hooked as before.

### v1.3.0 – Throwing Other Players (2026-12-27)

All players need 1.3.0. Saves, runs already begun and setup codes stay valid.

#### New in Co-op
- **Lift and throw other players**: With the Power Bracelet or the Power Glove equipped and another player right in front of you, the bracelet's button lifts him over your head. Press A or B again and he flies forward in an arc, exactly as far as a thrown bomb, and further with the Toss Ring. Hold a direction to throw diagonally.
- **Jumping off**: Whoever is carried gets free at any time with A or B.
- **Safe landing**: A wall stops him. If he would land in a pit, in lava, or in water without Zora's Flippers, he comes down on the last firm ground before it. Nothing can hit him on the way.
- **Where it does not work**: near bosses and mini-bosses, in the boss rush, in scenes, shops and side views, under water, in Multiworld and in Versus. If the carrier leaves the room or the connection breaks, he puts the other one down.

#### Fixed
- **Long Hook**: It now pulls another player across water, too. Until now he got stuck on the shore.

### v1.2.10 – Co-op Scenes and Item Display (2026-12-27)

All players need 1.2.10. Saves, runs already begun and setup codes stay valid.

#### Co-op Randomizer
- **Story scenes only once**: When one player has seen a scene to its end, it counts as seen for all connected players at once. That covers the Maku Tree and her messages at the dungeons, Nayru's rescue, the Maku Seed, King Zora, the pirates, Moblin's Keep and the witches. Whoever joins later or is in the other world gets them as well.
- **What belongs to a scene comes along**: If Link receives something there that is not part of the randomizer, such as the Maku Seed or the Goron Elder's key, everybody has it afterwards.
- **What stays with each player**: Trades, animal friends, purchases and secrets remain separate. The game does not remember a boss's entrance by itself. It is gone for everybody once the boss is beaten.
- In Multiworld and Versus each player still sees their own scenes.

#### Display
- **Seed Shooter and Slingshot from the other world** now show how many seeds are left next to the seed symbol.
- **Harp of Ages and all other cross items without seeds**: There is never a seed symbol or a number next to them.

### v1.2.9 – Bug Fixes (2026-12-27)

All players need 1.2.9. Saves, runs already begun and setup codes stay valid.

#### Randomizer
- **Common items stay in their world**: satchel, bombs, flippers, Roc's Feather, Power Bracelet, shovel and the plain boomerang only count where they belong. They count for both worlds only with `Shared inventory`. Until now the other world's feather, bracelet, shovel and plain boomerang were in the cross-world menu, too.
- **Cross-world menu**: it only shows what the game at hand does not know. In Holodrum that is the Harp of Ages, Switch Hook, Cane of Somaria and Seed Shooter, in Labrynna the Rod of Seasons, Magnetic Gloves, Slingshot, Roc's Cape and Magic Boomerang. With `Cross-world items` off the menu stays shut.
- **Logic**: new seeds no longer count on a common item helping in both worlds. So with cross-world items on, the same seed places the finds differently from 1.2.8, the daily seed included. Runs already begun with cross-world items keep the old rule, so they can still be finished.

#### Co-op
- **The same place after a game over**: players who are together in a room or a dungeon now have the same, newest place to get up again. Until now each had his own, and one of them sometimes woke up at the Maku Tree. Whoever is elsewhere on his own keeps his own place. In Multiworld and Versus race it stays separate.
- **Caves with stairs in the ground**: in co-op the game now remembers these ways in, too. The original does not.
- **Travel between the worlds**: after a trip to Vasu, a game over leads to the front of his shop and no longer to wherever you were last in that world.

### v1.2.8 (2026-12-27)

Saves, seeds, setup codes and runs already begun go on unchanged.

#### Music
- **Dropouts and stutter fixed**: on 60 Hz displays the sound buffer kept running empty, mostly after a change of world, a pause or a short hitch. You heard it as crackling, stutter or short silence. It now fills up again at once and stays full.
- **Music shuffle**: one tune from the side-view caves consists mostly of rests. In a dungeon or a village it sounded like music that had broken off. It is no longer handed out. In a run already begun, some places may play another tune than before.

#### Language
- **`DE | EN` switch**: at the top right of the start hub, the setup and the multiplayer menu, and first in the settings. Click it, or go all the way up in the start hub with the keyboard or a controller. All menus change at once, and the choice is kept.
- **First start**: the menus are German on a German system and English on any other. Until now they followed the language of the save.
- **More in German**: the settings, the controls and the page with the saves were in English only.

#### Setup menu
- **Three tabs**: `Game & Lobby`, `Randomizer-Pool` and `Comfort & Rules`, by click, with Q/E, L/R or the arrow keys. All options are still there.
- **Clearer what counts**: in the Normal and Boss rush modes the randomizer pool is grey and marked as off.
- **Easier to read**: the background behind the options is darker.

### v1.2.7 – Bug Fixes (2026-12-27)

One more plain bug hunt, with no new features. Saves, seeds and runs already begun go on unchanged. You can still connect with 1.2.6, but the co-op fixes only work for those who have 1.2.7.

#### Co-op and multiworld
- **Gohma and Veran in co-op**: if another player beat Gohma's claw, or Veran as a spider, while it was holding you, nobody let go of you again and you were stuck for good. Now they let you go first and fall afterwards.
- **A boss beaten while its scene still runs**: if you came into the boss's room later and were still in the scene before the fight (Plasmarine, Ramrock, Veran and others), you could never move again when another player beat the boss at that moment. The boss now falls only when the scene is over.
- **Boss rush with three, two of them down**: if the third, who was still standing, lost the connection for a moment, the run was over at once for the other two. Now they wait up to 30 seconds for him, as they do with two players.
- **Reconnecting very quickly**: if you came back within three seconds of a crash or restart, you could end up in the still empty place of another player. Now you wait briefly for your own.

#### Characters
- **Flicker when walking**: Shadow Link and every other character except Link jumped 8 pixels sideways for one frame with each step when walking up or down. Now they walk steadily in every direction.
- **Gone for a moment**: when lifting something, when opening the menu and when the game had to load for a moment, they sometimes vanished for one or two frames. Now they stay in sight.

#### Reverse finale
- **Onox and you fall at the same time**: as one of the villains the victory counted even though you had died in the same instant. The scene with Din broke off, Onox was gone, and the end of Seasons could no longer be reached. Now your death goes first and the fight begins again.

### v1.2.6 (2026-12-26)

An improvement to the boss rush for two and three players. Saves, seeds and runs already begun stay valid. You can still connect with 1.2.4, but it is best if everybody has 1.2.6. There was no 1.2.5.

- **Rewards of your own**: in the co-op boss rush the three podiums are now drawn for each player separately. Before, players with the same gear saw the same three things.
- **A clear state of the choice**: at the podiums it says "Choose your reward (1/3 ready)", and afterwards "Waiting for the others ..." with the names of those still choosing. As before, the next fight begins when all who are connected have chosen.
- The boss rush alone and all other modes are unchanged.

### v1.2.4 – Bug Fixes (2026-12-26)

Everybody who plays together needs 1.2.4. Saves, seeds and runs already begun go on unchanged. There are no new features.

#### Crashes and memory
- **Checklist in the normal game**: while counting the places the game read past the end of its table. That could crash, and the numbers were not quite right.
- **A new game after the main menu**: whoever left a run with the text of a find still open, or at the Maku Tree, and began another made the game write into memory it had already given back.
- **Memory is given back**: every trip to the main menu and every new start after a game over kept the memory of the old game.

#### Co-op and multiworld
- **Boss rush with shared hearts**: when a last blow arrived only after the boss had fallen or the podiums stood there, everybody lay there with 0 hearts for good. Nobody dies there any more.
- **Shared hearts with three players**: after somebody had been in the main menu or without a connection for a moment, his bar no longer followed the host's.
- **Doors and keys from another run**: what the others opened in the old co-op run while you were in the main menu could end up in your next game.

#### Smaller things
- **Boss rush**: the message about a new character lay over the rewards. It comes after the choice now.
- **Nayru and Din as travellers**: after a new start by way of the main menu their animation could be read from the wrong game.

### v1.2.3 – Bug Fixes (2026-12-26)

Everybody who plays together needs 1.2.3. Runs and seeds already going stay valid. A boss rush begun with 1.2.1 or 1.2.2 goes on, but with the new rule for a defeat.

#### Boss rush
- **Game over is final**: whoever falls without a potion no longer goes on with the same boss. The run ends, and a page shows the fight, the time, the bosses beaten and the gear. From there a new boss rush begins at fight 1, without the title and the file menu, or you go to the main menu.
- **Co-op**: whoever has fallen waits in a quiet arena. When the others win the fight he is back with half his hearts and the two hearts for the win. When all have fallen the run is over for everybody. With shared hearts it ends as soon as the common bar is empty. The host begins a new run, and the others are in it at once.
- **Connection lost**: when nobody fights any more because the others lost the connection, the game waits 30 seconds for them.
- **Save and quit** no longer gives hearts back: you go on with those Link had when you left.
- The pause menu says "Give up the boss rush" instead of "Give up the race", and that ends the run.
- Messages no longer cover the text at the podiums. Rupees and rings cannot be given away in the boss rush any more, as everybody is to have only what he chose.

#### All modes
- **Shared hearts**: damage could get lost when the game stuttered in that very frame.
- **Characters to unlock**: for the same reason a beaten boss was sometimes not counted.
- **log.txt**: the main menu kept adding the same needless line about the mods folder.
- **English texts**: the hints about the true finale and the messages when adding a ROM were always in German.

### 1.2.2 (2026-12-25)

Improvements to the boss rush. Runs and seeds already going stay valid, a boss rush begun with 1.2.1 too. You can still connect with 1.2.1, but it is best if everybody has 1.2.2.

- **Rewards in their own colours**: swords, bombs, the boomerang and other things had their colours mixed up on the podiums. Every picture has the palette of the game now, and every ring looks as it does in the ring menu.
- **More direct controls**: Link no longer jitters when he walks into a podium. A press of A in front of one is neither lost nor stuck. A boss that falls in the middle of an attack can no longer leave Link frozen. Half a swing or a raised shield does not come along into the next fight.
- **Cane of Somaria in Holodrum**: after every swing it asked whether Link wants to travel to the other world. That is fixed, in the normal game too.
- **Doors stay shut**: no way leads out of an arena, neither in the fight nor at the podiums. Whoever falls into a hole in Mothula's room no longer ends up one floor below, but gets up again in the arena.
- **On by itself**: after the choice the fanfare plays for about a second, then you go straight to the next arena. In co-op that begins once everybody has chosen. Meanwhile you read what you took and which boss is next.

### 1.2.1 (2026-12-25)

Everybody in a game needs 1.2.1. Runs and seeds already going stay valid. A boss rush begun with 1.2.0 goes on by the old rules.

#### The boss rush is a roguelike now
- **You begin** with 5 hearts, sword and shield Lv. 1, Roc's Feather, Power Bracelet, bombs and a satchel with Ember and Pegasus Seeds.
- **Four acts, 19 fights**, from easy to hard:
  1. Aquamentus, Dodongo, Mothula, Pumpkin Head, Head Thwomp
  2. Shadow Hag, Eyesoar, Smog, Gohma, Digdogger
  3. Manhandla, Gleeok, Medusa Head, Octogon, Plasmarine, Ramrock
  4. Veran, Onox, Twinrova and Ganon
- **After each win** 2 hearts come back instead of all. Whoever falls tries the same fight again, with as many hearts as at its beginning, at least half.
- **Three podiums** with rewards in plain sight. Stand before one to read its name and effect, A takes it:
  - Left: a heart container, full healing with a potion, from act 2 on the Blue Tunic (half damage).
  - Middle: a better sword (Lv. 3 from act 3 on), more bombs, Slingshot / Seed Shooter, from act 2 on the Red Tunic (double damage).
  - Right: Roc's Cape, Magic Boomerang, Cane of Somaria or an appraised ring for fighting.
- **In co-op** everybody chooses one of the rewards for himself. The next fight begins when all have chosen. Whoever comes later catches up on his choices.
- **On loan**: Switch Hook, Magnetic Gloves and other things a boss cannot be beaten without are in your hand for that fight.
- What you choose counts in both worlds. Roc's Cape, the boomerang and the cane are to the right of the item menu in the other one.
- The run summary shows what you had got together in the end.

### 1.2.0 (2026-12-25)

Everybody in a game needs 1.2.0; older versions cannot connect. Runs and seeds already going stay valid and unchanged.

#### New: daily seed and boss rush
- **Daily seed (today)** in the hub: seed and rules come from the computer's date, so on the same day everybody plays the same, alone and against the clock.
- **Boss rush** in the setup: the 16 dungeon bosses of Ages and Seasons, and then Veran, Onox, Twinrova and Ganon, one after the other. Link is well equipped and healed before each
  fight. Alone, for two or for three with shared boss health. Whoever falls begins again at the same boss, and the clock goes on.

#### New: four rules in the setup
- **Hero mode**: no hearts from grass, pots and enemies, heart rings and bought hearts don't heal, double damage. Only fairies and potions help.
- **Shared hearts**: one bar of life for all who are connected. Hits, healing and pieces of heart count for all.
- **Chaos chests**: about every 10th to 15th chest sets something off: a rain of rupees, a fairy, great speed, reversed controls for 8 seconds, two keese or a trip to the other world.
- **Music shuffle**: mixes the music of both games. The seed decides what plays where.

#### New: achievements, rings, setup code, summary
- 22 **achievements** in the hub and the pause menu. Six open tunic colours for Link: gold, black, violet, white, pink and turquoise. Those of RetroAchievements are now called
  "RetroAchievements" in the menu.
- **Rings** in the pause menu: appraise the ones you found (20 rupees, as with Vasu), put them into the ring box and wear one.
- **Copy code** and **Paste code** in the setup: seed, mode and all switches as a short text (`ORC12-...`).
- **Run summary** after the last boss with time, places, deaths, the others' finds and the setup code, also as `summary.txt` in the run's folder.

#### Fixed
- Whoever continued a "Versus race" or looked at that mode in the setup could see garbled text, at worst a crash (since 1.1.0).
- Damage, enemy speed and the boss switches now belong to the run. Before, what was last set in the setup counted when you went on.

#### Other
- `README.md` ends with an FAQ and first aid in German and English.

### 1.1.0 (2026-12-25)

Everybody in a game needs 1.1.0; older versions cannot connect. Runs and seeds already going stay valid and unchanged.

#### New: mix trades & heart pieces
- Both trading sequences are in the pool: in Ages from the Poe Clock to the Broken Sword, in Seasons from the Cuccodex to the Phonograph, and also the Noble Sword from Patch and in
  the Lost Woods. Each station wants to see its thing and gives a mixed find, with the right picture.
- Nothing you trade is lost. With several of them there is nothing to switch: each station spots its own.
- 16 free pieces of heart on the overworld, in caves and in a chest are places, too. That makes 42 more, 359 at most.
- The tracker has a page of its own, "Trades".

#### New: essence goal
- How many essences open the finale can be set: standard (8 per world), 1 to 8 per world, 1 to 16 of both worlds together, or random. Then the seed draws 4 to 14 of both
  worlds.
- The Maku Tree tells the number and how many you have. It is in the tracker and in `spoiler.txt`, too.

#### New: race mode and "Versus race"
- A clock `HH:MM:SS.d` in the picture and in the pause menu, from the first step to the last blow against Ganon. Below it is a seed code to compare.
- Closed are `spoiler.txt`, save states, the F5 jump, the emergency warp, fast-forward, cheats and mods that change the game. "Give up the race" in the pause menu lifts it all.
- New mode "Versus race": everybody plays the same seed on his own. At the end all see the ranking with place and time. In co-op everybody comes in together.

#### Mods
- `MODDING.md` is in German now, too, with all hooks and functions, the switch in the hub, and clear rules for multiplayer and races.
- A small example, `example-hello`, lies in the mods folder, switched off.

#### Other
- In the randomizer every time portal of Labrynna's overworld has a way back, also without the harp.
- Long explanations in the setup no longer cover the lines below them.

### 1.0.1 (2026-12-24)

#### Fixed: dead time portals in the randomizer (Ages)
- **The way to the Maku Path of the past was lost**: once the Maku Tree was saved, the portal beside Lynna City went out. Without the harp there was no way into the
  past any more. The portal back below the Maku Tree went out likewise with the Seed Satchel.
- In the randomizer **all time portals of the overworld are now active for good**, without the harp and whatever the story has come to. A portal that still lies under a bush or
  a rock has to be uncovered as before.
- The **entrance to the Maku Path** is always open in both ages. In the past it takes no shovel any more, and the portal back is there from the start.
- Whoever comes out of a portal has to step beside it once before it takes him again.

#### Other
- This holds at once for runs under way, as soon as you enter the screen. Finds and seeds stay the same.

### 1.0.0 (2026-12-23)

The first finished version. It is newer than every `1.x-beta`. It fixes what a large test run over all modes has brought up.

#### Fixed: dead ends in the randomizer
- **Ages, Crescent Island**: with the starting sword "Off", the sword was gone for good once the Tokays had stolen it (since 1.4.3). Feather and bracelet came back, as in the
  original, only for mystery and scent seeds, which may be missing in the randomizer. In the randomizer the Tokays steal nothing any more.
- **Seasons, Subrosia**: the Strange Brothers bury the stolen Roc's Feather, and the shovel could lie where only the feather leads. It now comes back by itself.
- **What is found is never lost**: what goes in a trade at the Tokays' shop or to a Like-like comes back, too. This also holds for runs under way in which
  something was stolen already.
- Tokays no longer hand out things that lie among the finds.

#### Fixed: multiplayer
- **Co-op came to a halt**: when a player stayed in the other world or in the pause menu for long, the queue of events ran full. Then no finds, doors or blows
  at a boss got through to anybody.
- A present (rupees, a ring) could arrive twice after a lost connection, and many presents at once were lost.
- Shared bosses: when a boss gets up again with a new bar, the blows of the faster player now count for the slower one, too.
- After a long separation the finds arrive at once instead of one every few seconds. Only what opens a way is told then.

#### Fixed: travel and display
- Whoever pressed another button after "Yes" on the first trip to the other world got stuck in the file selection. It does not flash up any more, either.
- Messages like "Mia is here" covered the answers "Yes" and "No" in text boxes. They now go to the top then.
- When an enemy vanished in the middle of a swap with the Switch Hook (Holodrum), Link stayed in the air.
- Messages like "Saved to slot 1" or "Sound off" now exist in German, and "Controller getrennt" in English.

#### Other
- Runs under way go on, and seeds give the same worlds as in 1.4.5. All players need 1.0.0.

### 1.4.5-beta (2026-12-23)
- **A larger item menu**: in widescreen the item menu goes on to the right, with the other world's cross items always in sight. The cursor just walks over the
  right edge to them, and back with left; A and B put them in hand. L/R (Q/E) jumps there. Without widescreen there is no room, so there it still switches.
- **New switch "Shared inventory"** in the randomizer's setup: satchel, bombs, flippers, Roc's Feather, bracelet, shovel and boomerang are found once for both
  worlds. A second find is the better version, those too many are rupees. Each world counts its own seeds and bombs. Sword, keys, tunes and seasons
  stay with their world. The logic knows of it. It is off by default.
- All players need 1.4.5.

### 1.4.4-beta (2026-12-23)
- **A true logic without a sword** when "Begin with sword" is off: the randomizer asks for the sword only where it really takes one. Elsewhere other things count:
  - Bushes: ember seeds, bombs, the bracelet, the switch hook and the magic boomerang.
  - Ordinary enemies: ember seeds (with the satchel), bombs and the Cane of Somaria. Switches and levers also with any boomerang.
  - Bosses, as far as they can be beaten without a blade, with just what they take.
- In Ages the worker in the Black Tower (shovel) can be had from the start, the chest in Lynna City with ember seeds, the caves in Deku Forest with the
  bracelet (the western one also takes the feather or ember seeds). In Seasons the two chests in Horon Village take bombs, and the bracelet or the magic
  boomerang.
- **Vasu fills up**: whoever comes into his shop without a sword and with fewer than 10 ember seeds or bombs gets some. So what the way needs can not run out.
- Runs already begun keep their rules. All players need 1.4.4.

### 1.4.3-beta (2026-12-23)
- **Begin with sword "Off" now counts in Oracle of Ages too**: Link begins without a sword in both worlds, with and without the intro. Both first swords
  are in the randomizer's pool. With the intro Impa has no sword for you, and the one bush between her forest and Lynna City is gone, so you can go on. Until now Link always got one in Ages, and that of Seasons always lay in its old chest.
- **Logic without a sword**: whatever lies behind bushes, enemies or switches waits for the sword of its world. Without one, the mayor of Horon and two
  chests in the Hero's Cave can be had in Seasons; the way begins there or with another player.
- **Your own character stays in sight**: after a change of worlds all players arrived at the very same spot, and another's character lay on top of yours. Now
  everybody arrives at a place of their own, and your own character is in front.
- Runs already begun keep their old rules. All players need 1.4.3.

### 1.4.2-beta (2026-12-23)
- One of the secret characters is gone, as it looked too coarse at Link's size. There are four now. Whatever else is unlocked stays so; whoever had chosen it
  plays as Link again.
- Players with an older version can no longer join: everybody needs 1.4.2.

### 1.4.1-beta (2026-12-23)
- **Show boss health bar** (on/off) in the setup, decided by the host for everybody. The bar now appears in every boss fight, alone, too, and no longer only in
  shared ones. It is hidden while a text box is up. Smog and Dodongo have no health points and so no bar.

### 1.4.0-beta (2026-12-23)

#### New
- **The finale the other way round**: whoever plays as one of the unlocked characters does not meet the usual enemy in the last fight. The credits and all
  that comes after follow as ever.
- **A banner for whoever is unlocked**: right after the victory the new character appears in the game with a fanfare, in the game's language (DE/EN/FR/ES/IT).
  It is stored in the same moment.

#### Changed
- **Locked characters are called `???`** and only show their silhouette and a mysterious hint.
- Two of the secret characters were bigger than doors and people. They are as big as Link now (16×16 pixels) and stand on the same spot.

### 1.3.0-beta (2026-12-23)

#### New
- **Character selection** in the hub, in the lobby and under Pause > Multiplayer, with an animated preview. Playable at once: Link, Nayru, Din, Farore,
  Princess Zelda and Impa. Only the looks change, and everybody sees them.
- **To be unlocked**, for good and for all saves: five secret characters. Until then the preview shows a silhouette and what to do.
- **Mods in the hub**: "Mods (N active)" lists the mods, switches them on and off and opens the `mods/` folder.
- This changelog.

#### Changed
- **World inventory on `Q`/`E`** instead of `Q`/`W`, so `W` is free. The banner names the buttons of the device used last: `[Q/E]` or `[L/R]`.
- With six item buttons, the default key for the right shoulder item is `E` as well.

#### Fixed
- Cross-world items have the pictures and colours of their own game in the inventory and in the item bar. Outlines and light areas used to be swapped.
  The harp is blue, as with the Tune of Ages.
- The same pictures have the right colours in the tracker, too.

### 1.2.0-beta (2026-12-23)
- **World inventory** on the normal inventory page instead of a panel of its own.
- **Harp of Ages and Rod of Seasons** take Link from the other world to Labrynna and Holodrum.
- **Nayru in Lynna City of the past** as another way to Holodrum.
- **Companion flutes**: optionally three separate flutes for Ricky, Dimitri and Moosh in the pool, changed with `Select`.
- **Logic**: in rare cases a seed could get stuck in the first dungeon of Ages.

### 1.1.0-beta (2026-12-23)
- **Cross-world items**: Switch Hook, Cane of Somaria and Seed Shooter in Holodrum; Magnetic Gloves, Slingshot, Roc's Cape and Boomerang in Labrynna.
- **Shared boss HP**: one health bar for all in the boss' room, 1.75 times for two, 2.5 times for three.
- **Owl hints**: owl statues tell where important finds lie, collected in a hint log for everybody.
- **Item and dungeon tracker** with tiles, levels and progress; an explanation of every option in the setup.

### 1.0.0-beta
The first version to be passed on, with all that had been made until then:

#### Playing together
- **Co-op for up to 3 players** in the home network and over the internet, everybody with a colour, a name and a screen of his own, between Windows and Linux, too.
- **Online without opening ports**: UDP hole punching with a lobby code, UPnP as the second way, an answer code as the fallback.
- Shared chests, doors, switches and events; the others on the world map and the dungeon map; calling (ping); giving rupees and rings;
  Switch Hook and Long Hook between players.
- A lobby that shows who is ready; enemy damage and speed can be set.

#### Two worlds, one adventure
- **Crossworld**: Oracle of Ages and Oracle of Seasons run together. Nayru and Din in Vasu's shop (or `F5`) take Link to the other world, and items, rings
  and rupees travel along.
- **True finale** with Twinrova and Ganon once both last bosses are beaten, without a password.

#### Randomizer
- **Solo, co-op and multiworld** across both games: chests, gifts, shops and prices, boss drops, essences, Gasha nuts, dungeon entrances and last bosses.
- **Keysanity**: small keys, boss keys, maps and compasses of all 16 dungeons in the pool.
- Seeds, presets, a spoiler file, a sword to begin with and an intro skip.

#### Comfort
- A start hub for mouse, keyboard and controller, widescreen, an emergency warp, automatic backup of the run before, programs for Windows and Linux.
