# Betrieb und Verhalten

Zurueck zur [README](../README.md). Diese Referenz ergaenzt die Einrichtung und
Befehlsuebersicht dort; alle Shell-Befehle werden im Repository-Root mit Bash
ausgefuehrt. Nominale Job-Intervalle, Audit-Frist und Erinnerungsoptionen stehen
in der automatisch geprueften [Repository-Referenz](../README.md#repository-reference).
Die zugrunde liegenden Quellen sind [App-Settings](../backend/src/infra/app_config.cpp),
[Startup-Jobs](../backend/src/main.cpp) und [Schema](../db/init.sql).

## CI / Docker Images

GitHub Actions builds Docker images for both services:

- `ghcr.io/<owner>/dpw-backend`
- `ghcr.io/<owner>/dpw-frontend`

Pipeline behavior:

- Pull requests to `main`: Dokumentations-/Unit-/Smoke-/API-Pruefungen und
  separat Produktionstest-Images fuer den Upgrade-Test; kein GHCR-Push.
- Push to `main` und tag `v*`: Pruefungen vor Veroeffentlichung beider
  Produktionsimages (Release, Debug-Auth deaktiviert).
- Der genehmigungspflichtige Debug-Deploy ist unabhaengig davon und setzt
  seine Testdaten bei jedem Deploy zurueck; er testet kein persistentes Upgrade.

Published tags include:

- `main` (branch builds)
- `latest` (default branch)
- `sha-<short-commit>`
- release tag name (for example `v1.2.3`)

### Persisted environment upgrade check

Every pull request to `main` also runs **Upgrade Compatibility / Persisted
Environment Upgrade**, independently of the fresh-install smoke/API suite.
The baseline is the most recent successful `CI` push run on `main`, whose
backend and frontend images have both been published. This follows production's
`latest` convention without racing two independently updated `latest` tags:
the check pulls matching `sha-<short-commit>` images, verifies both full revision
labels, and pins their digests for the entire run. A missing baseline or image
fails the check; it never silently substitutes a fresh install or another version.
The baseline revision, image digests and candidate merge revision are recorded
in the Actions job summary. This covers the previous published main version,
not every historical release or PostgreSQL major-version upgrade.

The check starts all four services using the baseline revision's production Compose
file (including its PostgreSQL/Redis versions) with isolated configuration,
no Docker socket access, and a random loopback HTTP port. The old backend initializes
the database before linked users, permissions, activities, programs, binary
attachments, forms, responses and encrypted settings are inserted. It then
recreates the containers using the PR Compose file and production PR images (Release, debug authentication
disabled), retaining the same PostgreSQL volume and cluster identifier.

It verifies container health and restart counts, frontend and proxied backend
HTTP health, pre-upgrade values and relationships, and secret decryption with the
unchanged configuration key. The backend image's bundled SQL must match the PR's
`db/init.sql`, preventing a stale packaged schema from becoming its own oracle.
A separate fresh PR environment supplies a canonical
schema reference (tables, columns/defaults, constraints, indexes, views, triggers,
functions, enums and sequences). The upgraded database must match it without
manually replaying SQL. A backend restart checks schema-sync idempotence.
Negative controls must detect changed data (including Event-template metadata),
schema drift and a stopped container.
Logs, schema comparisons and expected negative-control failures are retained as
the `upgrade-diagnostics` artifact, including on failure; test volumes are removed.

To reproduce with Docker Compose 2.24.4+ and Bash, first build production candidate
images using `backend/Dockerfile` (repository-root context) and
`frontend/Dockerfile` (frontend context), then run:

```bash
BASELINE_BACKEND_IMAGE=ghcr.io/reicham2/dpw-backend@sha256:<digest> \
BASELINE_FRONTEND_IMAGE=ghcr.io/reicham2/dpw-frontend@sha256:<digest> \
BASELINE_COMPOSE_FILE=/path/to/baseline/docker-compose.yml \
CANDIDATE_BACKEND_IMAGE=dpw-upgrade-backend:candidate \
CANDIDATE_FRONTEND_IMAGE=dpw-upgrade-frontend:candidate \
bash scripts/environment-upgrade-tests.sh
```

Only disposable test data is used; no deployment secrets are required. The script
generates a temporary encryption key shared across old, upgraded and reference
environments. Set `UPGRADE_RESULTS_DIR` to retain diagnostics in a chosen directory.
When adding intentional data transformations, update the fixtures/assertions to
express that migration explicitly rather than weakening the preservation check.

Quellen: [Upgrade-Workflow](../.github/workflows/upgrade.yml),
[Testskript](../scripts/environment-upgrade-tests.sh),
[isolierte Compose-Uebersteuerung](../scripts/upgrade-compose.yml).

## Selbst gehostete Rechtschreibprüfung

Produktions- und Entwicklungs-Compose starten einen internen LanguageTool-Server
(Version 6.8 aus dem Community-Image
[`erikvl87/languagetool`](https://github.com/Erikvl87/docker-languagetool);
der Digest ist in Compose fixiert). Der Dienst ist nur im privaten Compose-Netz
erreichbar und hat keinen veröffentlichten Host-Port. Der Backend-Endpunkt
akzeptiert nur angemeldete Anfragen und begrenzt Textgrösse und parallele Anfragen.
Geänderte Programmpunkt-Beschreibungen werden nach einer kurzen Schreibpause an
den lokalen Dienst gesendet, ohne eine laufende Prüfung anzuzeigen. Ein Klick auf
markierte Stellen öffnet Vorschläge; übernommen wird nur auf Klick, über den
normalen Editor und dessen Autospeicherung. Die Markierungen benötigen die
CSS Custom Highlight API.

Die integrierte Prüfung ist pro Benutzer im Profil ein- oder ausschaltbar und
standardmässig aktiviert, auch für bestehende Konten nach dem Upgrade. Bei
aktivierter Prüfung ist die Browser-Rechtschreibprüfung im Programmpunkt-Editor
ausgeschaltet; bei deaktivierter integrierter Prüfung übernimmt der Browser,
sofern er diese Funktion unterstützt. Die Einstellung wird in PostgreSQL beim
Benutzerkonto gespeichert und verändert weder Beschreibung noch Wörterbuch.

Einzelne als Rechtschreibfehler markierte Wörter können ausdrücklich zum
persönlichen Wörterbuch hinzugefügt werden. Dieses liegt benutzergebunden in
PostgreSQL (höchstens 500 Wörter, jeweils höchstens 100 Zeichen und 256 Bytes),
wird beim Löschen des Benutzerkontos entfernt und wirkt nur auf identische,
Unicode-NFC-normalisierte Rechtschreibtreffer, nicht auf Grammatik- oder
Stilregeln. Über `DELETE /api/proofreading/dictionary` mit JSON `{"word":"..."}`
kann ein angemeldeter Benutzer ein eigenes Wort wieder entfernen; nach einer
späteren Prüfung erscheint es gegebenenfalls erneut. Wörterbuchanfragen sind
auf 30 pro Benutzer und Minute begrenzt.

Die Prüfung verwendet Schweizer Standarddeutsch (`de-CH`) und die im Open-Source-
Server enthaltenen Regeln, nicht die cloudbasierten AI-Regeln; Dialekt und
Pfadi-Eigennamen können abweichen. Für den initialen Image-Pull ist Internetzugriff
nötig; der laufende Korrekturdienst sendet keine Texte an externe Anbieter. Es
gibt keinen gespeicherten Prüfverlauf oder LanguageTool-Datenträger. Die Compose-
Ressourcenbegrenzung beträgt 2 CPUs und 1,5 GiB RAM; der Java-Heap ist auf 768 MiB
begrenzt. Ist der Dienst nicht verfügbar, bleibt die Bearbeitung nutzbar; der
Fehler wird nicht im Editor angezeigt. Nach einer weiteren Textänderung versucht
die Prüfung es erneut. Nach einer Korrektur bleiben unveränderte Markierungen
während der erneuten Prüfung erhalten; überlappende Markierungen werden entfernt.
## Aktivitätsauswertung

Die Schaltfläche **Auswertung** oben auf der Aktivität öffnet die separate
Auswertungsansicht. Sie ist bis zum Aktivitätstag deaktiviert; am selben
Kalenderdatum ist sie unabhängig von der Uhrzeit verfügbar. Dort sammelt die
Aktivität einzelne kurze Punkte dazu, was gut lief, was verbessert werden kann
und welche Massnahmen mitgenommen werden. Über **Weiteren Punkt hinzufügen**
können pro Bereich weitere Einzelfelder ergänzt werden; pro Bereich gilt die
bestehende Grenze von 4000 Zeichen. Das allgemeine
optionale Rückmeldungsfeld steht am Ende. Bereits gespeicherte mehrzeilige
Einträge werden zeilenweise in diese Punkte übernommen. Die kompakte
Teilnehmendenzahl bleibt ein einzelner Zahlenwert; die angezeigte Zahl der
Rückmeldungen wird aus den vorhandenen Beiträgen berechnet.

Pro Aktivität und angemeldeter Person gibt es
höchstens einen Eintrag; erneutes Speichern aktualisiert den eigenen Eintrag,
und das Leeren aller Feedbackfelder (inklusive Bewertung) entfernt nur den
eigenen Eintrag.

Die Rückmeldung unterscheidet nach Rolle:

| Wer | Darf |
| --- | --- |
| Aktivitätsverantwortliche (Eintrag in der Verantwortlichenliste; Admins als Übersteuerung) | Tatsächliche Teilnehmendenzahl sowie tatsächliche Start- und Endzeit erfassen (`PUT /activities/:id/evaluation/actuals`) und zusätzlich eigenes Feedback abgeben |
| Alle anderen angemeldeten Personen mit Leserecht auf die Aktivität | Eigenes Feedback abgeben: Bewertung 0–10 («Wie gut war die Aktivität?»), dann die drei Punktelisten und das allgemeine Feld (`PUT /activities/:id/evaluation`); Ist-Werte sind schreibgeschützt |
| Personen ohne Zugriff, öffentliche Freigabelinks, Formulare, Gäste | Kein Zugriff |

Der Feedback-Endpunkt verlangt den Schlüssel `rating` (ganze Zahl 0–10 oder
`null` für Altbestand) und weist `actual_*`-Felder mit 400 zurück. Alle Personen
mit Leserecht sehen die gesammelten Beiträge samt Anzeigename als Tabelle mit
Bewertung (farbig, zusätzlich als Zahl mit Beschriftung «Bewertung N von 10»),
kurzen Zitaten und Änderungszeitpunkt; Zeile oder Schaltfläche klappt alle Details
auf, **Alle aufklappen** öffnet alle Zeilen.

Die tatsächliche Teilnehmendenzahl ist eine nichtnegative ganze Zahl oder
unbekannt, bis sie eingetragen wird; Start- und Endzeit sind `HH:MM` oder leer
und unabhängig voneinander (keine Reihenfolgeprüfung, damit Übernachtungen
möglich bleiben). Alle Ist-Werte sind unabhängig von geplanter Zeit,
Teilnehmendenzahl und Anmeldestatistiken und bleiben beim Löschen von Feedback
erhalten. Bestehende Feedbackeinträge bleiben bei der Schemaerweiterung
(`activities.actual_start_time/actual_end_time`, `activity_feedback.rating`)
unverändert, die Bewertung ist dort leer. Rückmeldungen werden beim endgültigen
Löschen der Aktivität mitgelöscht. Das Audit Log erfasst Änderungszeitpunkt,
Ist-Zahl und Ist-Zeiten, aber weder Bewertung noch Feedbacktexte oder Massnahmen.

## Einführungstour

Die Spalte `users.onboarding_pending` (Standard `true`) steuert die Einladung zur
Einführungstour, einen Dialog in der Bildschirmmitte. Neue Personen sehen ihn
beim ersten Login; beim Schema-Sync
erhalten auch bestehende Personen den Wert `true` und damit einmal die Einladung.

| Aktion | Wirkung auf `onboarding_pending` |
| --- | --- |
| **Tour starten**, dann **Schliessen** oder das **X** | `false` |
| **Nicht mehr anzeigen** | `false` |
| **Später**, das **X** oder ein Klick neben den Dialog | unverändert; der Dialog erscheint in der nächsten Browsersitzung wieder |
| Neustart über das **Fragezeichen** oben rechts | unverändert |
| **Admin > System > Einstellungen > Einführungstour** (nur Systemadministratoren, `POST /admin/onboarding/assign`) | `true` für alle oder die ausgewählten Personen |

Online-Personen erhalten eine Zuweisung sofort per WebSocket, alle anderen beim
nächsten Öffnen. Zuweisungen erscheinen im Audit Log als
«Einführungstour zuweisen», ohne die Namen der betroffenen Personen. Kapitel und Schritte
stehen in [onboardingSteps.ts](../frontend/src/utils/onboardingSteps.ts); jedes
Kapitel und jede Aktionsliste wird anhand der Rollenberechtigungen gefiltert, die
Administration ist nicht Teil der Tour. Deaktivierte Knöpfe (zum Beispiel
**Auswertung** vor dem Aktivitätstag) werden übersprungen, und die Texte erwähnen
keine Berechtigungen. Der aktuelle Schritt wird pro Person im `localStorage` des
Browsers gespeichert. Die Tour verdunkelt alles ausser dem erklärten Element;
Knöpfe wie **Neue Aktivität** oder **Bearbeiten** klickt die Person selbst an,
**Erstellen** wird nur erklärt. Fehlt ein solches Element (zum Beispiel weil der
Stufenfilter keine Aktivität zeigt) oder blendet das Layout es aus (der
Verbindungsstatus auf dem Handy), wird der Schritt übersprungen. Der Tour-Code wird nur geladen, solange die
Einladung oder die Tour sichtbar ist.

## Audit Log

Unter **System > Audit Log** sehen Benutzer mit der Rolle `admin` ein persistentes,
serverseitiges Journal wichtiger Aktionen. Der API-Endpunkt `GET /admin/audit-log`
prueft diese Berechtigung unabhaengig von der UI. Filter: `actor` (Name/ID),
`outcome` (`completed`, `rejected`, `unknown`, `pending`), `limit` (1–100, Standard 50)
und `before` (ID-Cursor). IDs werden als Strings geliefert; Seiten sind absteigend
nach Journal-ID geordnet und enthalten `next_cursor`.

Erfasst werden Anmeldung/Profil, Aktivitaeten inklusive Programmen und Material
(auch indirekte/bulk Aenderungen innerhalb einer Anfrage), Anhaenge, Freigabelinks,
Wetterort, Benutzer/Rollen/Abteilungen/Berechtigungen, Orte/Materialverantwortliche,
Systemeinstellungen/Wartung/Ersteinrichtung, Mailversand und Entwuerfe,
Eventveroeffentlichungen, Aktivitaetsimporte (Import, Einstellungen, Rueckgaengig,
Website-Abgleich), Vorlagen, Formularverwaltung/Antwortloeschung,
Ideenkiste und Fehlermeldungen. Eine Anfrage ergibt einen Journal-Eintrag, nicht
einen Eintrag pro betroffenem Datensatz. Automatische Hintergrundjobs, Lesezugriffe,
Polling, Push-Abonnements, Benachrichtigungs-Lesestatus und oeffentliche
Formularantworten werden nicht erfasst.

Das Journal speichert verifizierte Benutzer-ID und Anzeigenamen als Momentaufnahme,
Zeitpunkt, lesbare Aktion, Ressourcentyp, UUIDs, bekannte Einstellungsschluessel
und HTTP-Ergebnis. Die aufklappbaren **Details** zeigen erlaubte Metadaten wie Anzeigename,
Rolle, Stufe, Titel, Termin und Ort. Benutzer-/Profil-, Aktivitaets-, Rollen-,
Abteilungs-, Berechtigungs- und Orts-/Materialaenderungen zeigen vorher/nachher;
bei anderen Antworten werden nur erlaubte gespeicherte Metadaten angezeigt.
Verschachtelte Programm-/Materialaenderungen und sensible Freitexte werden nur als
geschuetzte Aenderung markiert. Es werden keine kompletten Request-/Response-Inhalte,
IP-Adressen, E-Mail-Adressen, Tokens, Freigabe-Slugs, Konfigurationswerte
(ausser der Audit-Aufbewahrungsdauer), Mailinhalte oder Formularantworten gespeichert.
Mailversand zeigt Empfaengeranzahl und optionale Aktivitaets-UUID, nicht Empfaengeradressen
oder Betreff. Metadaten sind auf 300 Bytes plus Kuerzungszeichen begrenzt.
Alte Eintraege ohne Details bleiben lesbar; fehlende historische Details werden nicht erfunden.
Ohne verifizierte Anmeldung bleibt der Akteur leer.
Erstregistrierung verwendet bis zur Anlage des Benutzers die verifizierte Microsoft-ID.
Historie bleibt nach Benutzer-/Ressourcenloeschung innerhalb der Aufbewahrungsfrist erhalten.
Unter **System > Einstellungen > Allgemein > Audit Log Aufbewahrung (Tage)** ist
die Frist konfigurierbar; Standard und Bereich stehen in der README-Referenz. Optional setzt
`DPW_AUDIT_RETENTION_DAYS` die Frist per ENV (sperrt den UI-Wert).
Der Cron-Job `audit-retention` loescht beim Start und danach im konfigurierten Intervall alle
Eintraege, die aelter als die Frist sind, einschliesslich alter offener/unterbrochener
Eintraege. Eine geaenderte Frist gilt beim naechsten Lauf; bei normal laufendem Job koennen
Eintraege bis zum naechsten Intervall vorhanden sein. **System > Cron-Jobs** zeigt
Zustand und Fehler; Pausieren setzt auch die automatische Loeschung aus.
Es gibt keine Archiv-/Exportfunktion; abgelaufene Eintraege werden endgueltig geloescht.

Die Tabelle zeigt zunaechst nur Aktion, Ziel, Ausgang und eine kurze Felduebersicht.
Ein Klick auf eine Zeile oder den per Tastatur erreichbaren Aktionsknopf oeffnet
die vollstaendigen Details (inklusive IDs und HTTP-Status); ein weiterer Klick
schliesst sie. Nur ein Detailbereich wird gleichzeitig gerendert.
Die kompakten, einzeiligen Zeilen liegen in einem auf 60 % der Fensterhoehe
(maximal 36 rem) begrenzten Scrollbereich mit feststehender Tabellenkopfzeile.
Lange Texte werden in der Uebersicht gekuerzt; vollstaendige Namen stehen im
Detailbereich und als Tooltip bereit. Der Scrollbereich ist per Tastatur erreichbar.
Aufklappen nutzt die bereits geladene, auf 50 Eintraege begrenzte Seite und erzeugt keine
weitere API-/DB-Anfrage. Es gibt kein automatisches Audit-Polling.

Der Schreibpfad behaelt die drei fuer die Haltbarkeit notwendigen Journal-Schritte
(Intent, verifizierter Akteur, Abschluss) bei; wiederholte Auth-Pruefungen derselben
Anfrage schreiben den Akteur nicht erneut. Die Anmeldung aktualisiert ihren
Akteurssnapshot nach Benutzeranlage weiterhin explizit. Vorher-Zustaende von
Orten/Materialverantwortlichen werden per Primaerschluessel statt per Vollistenabfrage
gelesen; Benutzer-/Abteilungspruefungen verwenden vorhandene Snapshots erneut.
Bereits vorbereitete Details werden beim Abschluss verschoben statt kopiert und
Antwort-JSON wird nur geparst, wenn Ressourcen-ID oder Details noch fehlen.
Pagination sortiert numerisch ueber den ID-Index statt OFFSET oder Textsortierung;
der Retention-Job hat einen Zeitindex und laeuft im vorhandenen Worker, nicht im
HTTP-Thread. Die optionale Teilnamensuche kann bei fehlenden Treffern weiterhin
den Verlauf durchsuchen; sie wird nur auf explizite Filteranfrage ausgefuehrt.

Vor Ausfuehrung wird ein `pending`-Eintrag dauerhaft geschrieben; ist dies nicht
moeglich, wird die Aktion mit HTTP 503 blockiert. Erst nach der Handler-Antwort
wird `completed` (2xx), `rejected` (4xx) oder `unknown` (andere Ergebnisse/Abbruch)
gespeichert. Dies beschreibt den **Anfrageausgang**, nicht einen atomaren Rollback
aller DB-/externen Effekte: bei Fehlern koennen Teilaktionen bereits erfolgt sein.
Ein Crash kann `pending` hinterlassen. Scheitert das abschliessende Schreiben,
wird explizit HTTP 500 mit Hinweis auf moeglicherweise ausgefuehrte Aktionen
zurueckgegeben und ein Betriebsfehler protokolliert; vor einem erneuten Versuch
den Zustand pruefen. Audit-Schreiboperationen werfen bei DB-Fehlern, statt Erfolg
vorzutaeuschen. `audit_events` wird additiv durch den bestehenden Schema-Sync angelegt.
Bekannte Fehler der WordPress-Synchronisierung markieren auch bei unveraendertem
HTTP-2xx-Verhalten den Audit-Ausgang als `unknown`.

Audit-Regression: Frontend `npm test -- src/components/AuditLogPanel.test.ts`,
Backend ueber `backend/Dockerfile.test`; zusaetzlich
`AUDIT_BASE_URL=http://127.0.0.1:<frontend-port>/api AUDIT_BACKEND_URL=http://127.0.0.1:<backend-port> AUDIT_DB_CONTAINER=<name> node scripts/test-audit.mjs`
gegen einen **wegwerfbaren, mit `db/seed.sql` vorbereiteten Debug-Backend/DB-Stack**.
Die Ports liefert `docker compose -f docker-compose-dev.yml port frontend 80`
und `docker compose -f docker-compose-dev.yml port backend 8080`.
Bei abweichendem DB-Benutzer `AUDIT_DB_USER` setzen. Der Integrationstest injiziert
gezielt DB-Schreibfehler und veraendert Testdaten; niemals gegen Produktion ausfuehren.
CI fuehrt ihn vor der bestehenden API-Suite im isolierten Teststack aus.

Quellen: [Audit-Handler/Journal](../backend/src/infra/audit.cpp),
[Audit-Aktionen](../backend/src/infra/audit_actions.cpp),
[DB-Retention](../backend/src/db/db_audit.cpp),
[Regressionstest](../scripts/test-audit.mjs).

## Event-Vorlagen

**Admin > Vorlagen > Events** verwaltet mehrere benannte Vorlagen je Stufe,
alphabetisch nach Namen, mit Titel, Rich-Text-Inhalt und einem optionalen
Standard. Anlegen, Bearbeiten, Standardwahl und Loeschen verwenden weiterhin
`event_templates_scope` (`none`, `own_dept`, `all`); die API prueft diese
Berechtigungen unabhaengig von der UI. Neue Vorlagen werden erst durch
**Speichern** angelegt. Bestehende Vorlagen speichern automatisch und vor
**Zurueck** oder einem Stufenwechsel. Schlaegt das Speichern fehl, bleibt der
Editor mit den lokalen Aenderungen offen. Lokale Entwuerfe sind je Vorlage
getrennt, neue Entwuerfe je Stufe; auch bisherige Stufen-Entwuerfe sind
wiederherstellbar. Nicht verfuegbarer Browserspeicher wird als Fehler angezeigt.

Listen, Standardmarkierung und Aktionsschaltflaechen folgen der Darstellung
der Mail- und Formularvorlagen. Der Editor verwendet wie die Mailvorlagen
eine Namenskarte, darunter Titel und Rich-Text-Inhalt sowie **Zurueck** und
**Speichern** am Ende; die Stufenauswahl bleibt auch im Editor erreichbar.

Beim Erstellen eines Events oeffnet **Als Event veroeffentlichen** die
Vorschau mit der Standard-Vorlage der Aktivitaetsstufe. Ohne Standard bleibt
die Auswahl **Keine Vorlage**, der Aktivitaetstitel wird uebernommen und der
Inhalt bleibt leer. Alternativen sind alphabetisch auswaehlbar; geaenderter
Titel/Inhalt wird erst nach Bestaetigung ersetzt. Bei bereits gespeicherten
Events bleibt der gespeicherte Inhalt beim Oeffnen erhalten, unabhaengig von
spaeteren Vorlagenaenderungen. Vorlage und Variablen werden nur in die Vorschau
uebernommen; gespeichert/veroeffentlicht wird der abschliessend bearbeitete
Event-Inhalt. Formularlinks, relative Datumsvariablen, `{{roter_faden}}` und
die bestehende WordPress/EventON-Synchronisierung bleiben erhalten.
Publizierende Benutzer laden die Auswahl ueber
`GET /activities/:id/event-template-context`, das die konkrete Aktivitaet mit
`event_publish_scope` prueft; Vorlagenverwaltung ist dafuer nicht erforderlich.

Das Zeitfenster des Website-Events kommt aus Datum, Start- und Endzeit der
Aktivitaet (bei jedem erneuten Veroeffentlichen aktualisiert; eine Endzeit vor
der Startzeit endet am Folgetag). EventON liest `evcal_srow`/`evcal_erow` als
Wanduhrzeit in UTC; 14:00 wird deshalb im Sommer wie im Winter als 14:00 UTC
gesendet ([Umrechnung](../backend/src/utils/activity_helpers.cpp)). WordPress
uebernimmt diese Felder nur, wenn sie fuer die REST-API registriert sind. Fehlt
Start oder Ende in der Antwort, zeigt die Website die EventON-Standardzeit; das
Backend protokolliert dann `did not store evcal_srow/evcal_erow` und markiert den
Audit-Ausgang als `unknown`. Beim Import zaehlt die Abschlusszeile des
Hintergrund-Abgleichs solche Events als `without EventON time`; sie bleiben mit
WordPress verknuepft (kein Duplikat beim erneuten Versuch), bis die Website die
Felder freigibt und das Event erneut veroeffentlicht wird.

Der Schema-Sync ergaenzt `event_templates.name` und `is_default`, entfernt
die bisherige Eindeutigkeit der Stufe und erhaelt bestehende IDs, Zeitstempel,
Titel/Inhalte sowie Event-Veröffentlichungen. Alte Vorlagen heissen
**Standard** und werden zum Standard ihrer Stufe. Ein partieller eindeutiger
Index erlaubt hoechstens einen Standard pro Stufe; Standardwechsel werden
transaktional ueber die Stufenzeile serialisiert. Loeschen oder Aufheben des
Standards befoerdert keine Alternative und wiederholter Schema-Sync legt
geloeschte Event-Vorlagen/Standards nicht erneut an.

`POST /event-templates` legt benannte Vorlagen an, `PUT /event-templates/:id`
aendert nur uebermittelte Felder, `DELETE /event-templates/:id` loescht eine
Vorlage. Kollaborative Editorraeume verwenden Stufe **und** Vorlagen-ID;
Sperren und Updates verschiedener Vorlagen sind getrennt. Nicht geaenderte
Felder werden beim Speichern nicht mit aelteren Clientwerten ueberschrieben.
Wird die geoeffnete Vorlage von jemand anderem geloescht, bleibt der eigene
Inhalt als explizit speicherbarer neuer Entwurf erhalten.
Die bisherigen Stufen-APIs bleiben kompatibel: `GET /event-templates/:department`
liefert den Standard, andernfalls die alphabetisch erste Vorlage;
der entsprechende `PUT` aktualisiert diese Vorlage und setzt sie zum Standard
(oder legt **Standard** an, wenn keine existiert). Diese Kompatibilitaetswahl
ist kein automatischer Standard fuer die neue Event-Vorschau.

Regressionen: [SQL](../backend/tests/test_event_templates.sql),
[Schema-Upgrade](../scripts/schema-upgrade-tests.sh),
[Event-API](../scripts/api-event-template-tests.mjs) und
[WebSocket-Berechtigungen](../scripts/api-websocket-tests.mjs).
CI fuehrt sie im isolierten Teststack aus. Fuer die Event-API lokal nur
einen **wegwerfbaren Debug-Stack** mit `db/seed.sql` und
`scripts/api-auth-fixtures.sql` verwenden:
`DPW_API_BASE_URL=http://127.0.0.1:<frontend-port>/api node --test scripts/api-event-template-tests.mjs`.
Der Test aendert Standardauswahl und Testdaten; niemals gegen Produktion ausfuehren.

## Aktivitäten-Import aus der Excel-Datenliste

**Administration > Import** ist nur für Systemadministratoren sichtbar (Rolle
`admin` oder `user_role_scope = all`); die API unter `/admin/activity-import`
prüft dieselbe Berechtigung. Hochgeladen wird die jährliche Datenliste als `.xlsx`
oder `.xlsm` (höchstens 10 MB, ältere `.xls` zuerst in Excel als `.xlsx` speichern).
Die Datei wird nur im Browser gelesen ([Parser](../frontend/src/utils/activityImport.ts));
Makros werden nicht ausgeführt und die Datei wird nicht gespeichert.

Gelesen wird das erste Tabellenblatt. Die Kopfzeile wird über die Spalten
«Termin», «Aktivität» und «Wer?» erkannt, das Jahr aus dem Titel (z.B.
«Datenliste 2027»). Excel-Datumswerte werden mit ihrem eigenen Jahr übernommen;
als Text erfasste Daten wie `09.01` erhalten das Jahr aus dem Feld
**Jahr für Daten ohne Jahresangabe**. Monatszeilen, leere Zeilen und alles ab der
Zeile «LEGENDE» werden übersprungen. Bei einem Zeitraum wird nur am Startdatum
eine Aktivität erstellt.

Einstellungen (im Tab **Einstellungen**, gespeichert in PostgreSQL):

- **Aktivitätstypen**: Name, Suchbegriff, Start- und Endzeit, aktiv. Ein Termin
  passt, wenn die Spalte «Aktivität» den Suchbegriff enthält (Gross-/Kleinschreibung
  egal); bei mehreren Treffern gilt der oberste Typ. Standard bei neuen Installationen:
  Schnuppertag («Schnupper», 13–16 Uhr), Plauschabig («Plauschabend», 18–21 Uhr),
  Aktivität («Aktivität», 13–16 Uhr). Diese **Standardtypen** gelten für jede Stufe.
  Die Typen sind aufklappbar nach **Standard für alle Stufen** und je Stufe
  gegliedert; mit **Eigene Typen für diese Stufe** erhält eine Stufe eigene Typen: Sie starten als Kopie
  der Standardtypen und ersetzen sie danach für diese Stufe vollständig (mindestens
  ein Typ). Ausschalten führt die Stufe zu den Standardtypen zurück. Bestehende
  Installationen behalten nach dem Schema-Sync für alle Stufen die Standardtypen.
- **Legende**: Codes der Spalte «Wer?» (Standard: PI, P, W, B, PIL, PL, WL, BL,
  AL, StL, L, ER, E, Präs, APV). In der Excel-Datei ist die Legende ein Bild und
  wird daher hier gepflegt.
- **Stufen**: Für eine Stufe wird eine Aktivität erstellt, wenn einer ihrer Codes
  in «Wer?» steht. Einträge wie «Interessierte L» zählen mit dem letzten Wort.
  Beim ersten Schema-Sync werden bestehende Stufen namens Pfadi (P, PI),
  Wölfli/Wölfe (W) und Biber (B) zugeordnet; andere Stufen bleiben ohne Codes.

Die Standards werden nur angelegt, wenn die Import-Tabellen neu entstehen;
gelöschte Codes, Typen oder Zuordnungen legt ein späterer Schema-Sync nicht neu an.

Vor dem Import zeigt eine Tabelle pro Termin (Datum, Titel, Typ/Zeit, «Wer?») und
Stufe, welche Aktivitäten erstellt werden, mit Totalen pro Stufe. Jede Stufe wird
mit ihren eigenen Typen geprüft: Unterscheiden sich die Zeiten, steht «je nach
Stufe» und die Zeit in der Stufenspalte; passt kein Typ einer Stufe, wird sie für
diesen Termin nicht angeboten («–»). Nicht passend ist ein Termin erst, wenn er zu
keiner Stufe passt. Angewählt sind
die Stufen laut «Wer?»; einzelne Einträge sind abwählbar, und weitere Stufen mit
Import-Codes lassen sich per Klick zusätzlich anwählen. Nicht passende Termine sind aufklappbar aufgelistet,
unbekannte Codes werden gemeldet. Eine Aktivität gilt als bereits vorhanden, wenn
in derselben Stufe am selben Datum eine nicht gelöschte Aktivität mit gleichem Titel
existiert (Gross-/Kleinschreibung egal); sie wird angezeigt, aber nicht erneut
erstellt. Ausgefüllt werden nur Titel (Text der Spalte «Aktivität»), Datum, Start-
und Endzeit und Stufe; Ziel und Ort bleiben leer. Ein Import ist eine Transaktion
und erzeugt keine Benachrichtigungen.

**Als Event veröffentlichen**: Ist die WordPress-Anbindung konfiguriert, kann beim
Import gewählt werden, alle Aktivitäten zusätzlich als Event zu veröffentlichen.
Titel und Inhalt kommen aus der **Standard**-Eventvorlage der Stufe, mit denselben
Variablen wie bei «Als Event veröffentlichen» (Werte HTML-maskiert;
`{{formular_link}}` wird zu seinem Linktext, da importierte Aktivitäten kein
Formular haben). Ohne Standardvorlage erhält das Event den Aktivitätstitel und einen
leeren Inhalt; die Vorschau warnt davor. Die Event-Einträge werden mit dem Import
gespeichert, die Übertragung zu WordPress/EventON läuft danach im Hintergrund mit
eigener Datenbankverbindung (pro Import höchstens ein Lauf). Der Verlauf zeigt
«x von y Events veröffentlicht»; **Erneut versuchen** überträgt fehlende Events.
Bei einem Neustart unterbrochene Läufe werden nicht automatisch fortgesetzt.

**Verlauf & Rückgängig** listet die letzten 20 Importe. Innerhalb von 14 Tagen
löscht **Rückgängig** alle noch vorhandenen Aktivitäten des Imports endgültig
(ohne Papierkorb), auch inzwischen bearbeitete oder in den Papierkorb verschobene,
mit allem, was an ihnen hängt (u. a. Anmeldeformulare mit Antworten, Programm,
Anhänge, Event-Veröffentlichungen, Mailverlauf und Entwürfe); die Bestätigung nennt
deren Anzahl. Veröffentlichte Website-Events dieser Aktivitäten werden im
Hintergrund von WordPress gelöscht, auch solche, die ein noch laufender
Veröffentlichungs-Abgleich erst nach dem Rückgängigmachen erstellt; nicht löschbare
Events bleiben vermerkt und können mit **Erneut versuchen** nochmals entfernt werden.
Importe ohne neue Aktivität werden nicht im Verlauf gespeichert.

Endpunkte: `GET`/`PUT /admin/activity-import/config`,
`POST /admin/activity-import/preview` (nur Duplikatprüfung, nicht im Audit Log),
`POST /admin/activity-import`, `GET /admin/activity-import/batches`,
`POST /admin/activity-import/batches/:id/undo` und
`POST /admin/activity-import/batches/:id/website-sync`. Quellen:
[Handler](../backend/src/handlers/activity_import.cpp),
[Datenbank](../backend/src/db/db_activity_import.cpp),
[Hintergrund-Abgleich](../backend/src/infra/activity_import_sync.cpp).
Regressionen: [Backend](../backend/tests/test_activity_import.cpp),
[Frontend](../frontend/src/utils/activityImport.test.ts),
[Schema-Upgrade](../scripts/schema-upgrade-tests.sh) und
[API](../scripts/api-activity-import-tests.mjs). Die API-Tests ändern Testdaten;
nur gegen einen **wegwerfbaren Debug-Stack** mit `db/seed.sql` und
`scripts/api-auth-fixtures.sql` ausführen:
`DPW_API_BASE_URL=http://127.0.0.1:<frontend-port>/api node --test scripts/api-activity-import-tests.mjs`.
Mit `DPW_ACTIVITY_IMPORT_WP_TESTS=1` prüft der Test zusätzlich das Veröffentlichen
und Entfernen von Website-Events; das setzt eine WordPress-Anbindung an einen
Test-Ersatz voraus, niemals an die echte Website.

## Relative Datumsvariablen in Vorlagen

Formular-, Mail- und Event-Vorlagen unterstützen `{{datum|-7}}` (langes deutsches
Datum) und `{{datum_kurz|-7}}` (`DD.MM.YYYY`), z.B. `Anmeldung bis {{datum_kurz|-7}}`.
Bei einer Aktivität am 15.07.2026 ergibt das `Anmeldung bis 08.07.2026`.
Die Zahl nach `|` ist frei wählbar: negative ganze Zahlen ziehen Kalendertage ab,
positive ganze Zahlen addieren sie, `0` lässt das Datum unverändert. Ein führendes
`+`, Leerzeichen oder Dezimalzahlen sind nicht zulässig. Ohne Versatz bleiben
`{{datum}}` und `{{datum_kurz}}` unverändert unterstützt.

Monats-/Jahreswechsel, Schaltjahre und Sommerzeit werden als Kalendertage behandelt,
nicht als lokale Zeitdauer. Ungültige Versätze, ungültige Aktivitätsdaten oder
Ergebnisse außerhalb von `0001-01-01` bis `9999-12-31` lassen die Variable sichtbar
unverändert. Formularvariablen werden beim öffentlichen Abruf anhand der verknüpften Aktivität
ersetzt (Titel, Fragen, Untertitel und Auswahlbeschriftungen); Mail-/Event-Vorlagen
werden beim Anwenden expandiert. Dies berechnet einen Datumstext und schließt ein
Formular nicht automatisch. Beispiele stehen im Menü „Verfügbare Variablen“.

## Datenbank-Schema-Sync (init.sql)

Es gibt bewusst keine separaten Migrationsdateien.
[db/init.sql](../db/init.sql) ist die einzige Quelle fuer das gesamte Schema.

Beim Start des Backends wird `init.sql` automatisch in einer Transaktion ausgefuehrt, auch gegen bereits existierende Datenbanken.
Dadurch kann ein neues Backend-Image mit einer alten DB gestartet werden, und die DB wird auf den aktuellen Stand gebracht.

`init.sql` wird mit dem Backend-Container ausgeliefert (`/etc/dpw/init.sql`) und nicht als Volume gemountet.

Eigenschaften:

1. Advisory-Lock verhindert parallele Schema-Syncs durch mehrere Backend-Instanzen.
2. Ausfuehrung ist transaktional (bei Fehlern Rollback).
3. Vor dem Sync wird ein temporaerer DB-Snapshot erzeugt; bei Sync-/Verifikationsfehlern
   wird dessen Wiederherstellung versucht. Scheitert sie, wird der Fehler explizit
   gemeldet und der Backend-Start abgebrochen. Das ist kein externes Backup.
4. Backend und Schema-Sync nutzen dieselbe Datei `db/init.sql`.

Wichtig fuer zukuenftige Schema-Aenderungen:

1. Alle Aenderungen ausschliesslich in `db/init.sql` pflegen.
2. Statements idempotent halten (`IF NOT EXISTS`, `ON CONFLICT`, additive `ALTER TABLE ... ADD COLUMN IF NOT EXISTS`).
3. Keine implizit destruktiven Aenderungen ohne explizite, beabsichtigte SQL-Logik.

Der Snapshot wird nach dem Startversuch entfernt. Vor einem Produktiv-Upgrade
ein externes Backup von PostgreSQL erstellen und dessen Wiederherstellbarkeit
pruefen; den unveraenderten `DPW_CONFIG_ENCRYPTION_KEY` separat sicher bewahren.
Ein altes Image gegen eine bereits veraenderte Datenbank ist kein garantierter
Rollback. PostgreSQL-Major-Upgrades brauchen eine eigene Migrationsstrategie.
Implementierung: [Schema-Sync](../backend/src/db/db_connection.cpp).

Das optionale Aktivitätsfeld «Roter Faden» wird beim Schema-Sync automatisch
hinzugefügt. Bestehende Aktivitäten bleiben unverändert und haben zunächst
keinen roten Faden. Ältere Clients können weiterhin speichern, ohne dieses
Feld zu überschreiben. Bei getrennten Rollouts sollte das Backend vor dem
Frontend aktualisiert werden. Ist noch ein älteres Backend aktiv, wird das
Eingabefeld beim Erstellen und Bearbeiten bis zum Backend-Update deaktiviert;
bereits vorhandene lokale Entwürfe bleiben erhalten.

Der rote Faden kann in der Aktivität erfasst und bearbeitet werden; er erscheint
auch in der geteilten Ansicht und im Word-Export. In Formular-, Mail- und
Eventvorlagen steht er als `{{roter_faden}}` zur Verfügung. Beim Wechsel zur
Ansicht werden ausstehende Änderungen sofort zum Speichern angestossen. Bestätigt
das Backend den roten Faden nicht, wird ein Fehler angezeigt und der lokale
Entwurf bleibt erhalten, sofern der Browserspeicher verfügbar ist.

Die aktuelle Befehls-/Testuebersicht mit Warnungen fuer destruktive Targets steht
in der [README](../README.md#tests). Mit lokalen Make-Tests wird nicht automatisch
die komplette CI-Matrix ausgefuehrt.

Die API-HTTP- und Berechtigungsregressionstests laufen gemeinsam über die
Postman-Collection. Echtzeitberechtigungen über WebSockets werden ergänzend mit
einem separaten Node-Test geprüft, rollenübergreifende Regeln (Benutzerverwaltung,
Rollenberechtigungen, Mail-/Formularentwürfe, Formularantworten) mit
[api-permission-tests.mjs](../scripts/api-permission-tests.mjs).

## Web Push / PWA Benachrichtigungen

```bash
make generate-vapid-keys
```

Der Befehl ist weiterhin nutzbar, aber nicht mehr zwingend noetig. Wenn keine VAPID-Werte
per ENV gesetzt sind, erzeugt der Backend-Start ein Schluesselpaar automatisch und speichert
es verschluesselt in der DB.

Optional per `.env` setzbar:

- `DPW_VAPID_PUBLIC_KEY`
- `DPW_VAPID_PRIVATE_KEY`
- `DPW_VAPID_SUBJECT`

Zusätzlich fuer oeffentliche Links (z. B. in Benachrichtigungen/Mails):

- `DPW_PUBLIC_URL` (z. B. `https://dpw.example.org`)

## Vorlagenvariablen

Die vorhandenen Variablen (z. B. `{{titel}}`, `{{datum_kurz}}`, `{{ort}}`
und `{{abteilung}}`) funktionieren auch im Mail-Betreff, im Formular-Titel
und im Event-Titel.

- Mail-Betreff und Event-Titel werden beim Laden der Vorlage als Klartext
  aufgeloest; `{{formular_link}}` und `{{formular_link|Anmelden}}` ergeben
  dort die Formular-URL statt HTML. Die Vorschau kann vor dem Versand bzw.
  Publizieren bearbeitet werden.
- Der Name einer Formularvorlage wird beim Erstellen als Formular-Titel
  uebernommen. Ein selbst eingegebener Titel bleibt beim Vorlagenwechsel
  erhalten. In Vorlagen und Entwuerfen bleiben die Variablen stehen.
  Beim Erstellen wird der Titel mit den aktuellen Aktivitaetsdaten
  aufgeloest und gespeichert, sodass auch Verwaltung und Editor sofort
  den fertigen Titel anzeigen. Variablen in den Fragen werden weiterhin
  erst im oeffentlichen Formular ersetzt.
- Unbekannte Variablen bleiben unveraendert. Rich-Text-Inhalte behalten
  ihre bisherige Formatierung und Linkdarstellung.

## Wartungsmodus

Unter **Admin > System > Wartungsfenster** koennen Admins den Wartungsmodus
manuell aktivieren oder Wartungsfenster planen. Solange er aktiv ist, koennen
sich nur Benutzer mit der Rolle `admin` anmelden. Angemeldete Admins sehen
einen nicht ausblendbaren Hinweis mit der konfigurierten Wartungsnachricht.
Der Hinweis folgt dem aktuellen Serverstatus (WebSocket und Status-Polling),
auch bei geplanten Wartungsfenstern, und verschwindet nach deren Ende.
Danach wird ein Hinweis zum Neuladen angezeigt.

Bereits angemeldete Nicht-Admins werden nach dem Speichern ausstehender
Aenderungen auf die Wartungsseite umgeleitet (maximal 1,5 Sekunden Wartezeit).
Bestehende API- und WebSocket-Sitzungen bleiben bewusst zugaenglich, damit
dieses Speichern moeglich ist; der Wartungsmodus ist keine serverseitige
Zugriffssperre fuer bestehende Tokens. Oeffentliche Formulare, Freigabelinks
und der Wartungsstatus bleiben erreichbar. Die Wartungsseite prueft regelmaessig,
ob die Anwendung wieder verfuegbar ist.

Die Banner gelten auch fuer geplante/wiederkehrende Fenster. Eine zuvor
geschlossene Planungswarnung blendet den aktiven Admin-Hinweis nicht aus.
Wartungsmodus stoppt keine Hintergrundjobs und ersetzt keine konsistente
Datensicherung oder das Stoppen von Schreibern vor einem Upgrade.
Quellen: [Wartungs-Handler](../backend/src/handlers/setup_maintenance.cpp),
[Frontend-Banner](../frontend/src/components/MaintenanceBanner.vue).

Der Wartungs-Integrationstest laeuft gegen einen wegwerfbaren Debug-Stack mit
[Auth-Fixtures](../scripts/api-auth-fixtures.sql). `<frontend-port>` ersetzen:

```bash
DPW_API_BASE_URL=http://127.0.0.1:<frontend-port>/api node --test scripts/api-maintenance-tests.mjs
```

## Funktionen ein- und ausschalten

Unter **Admin > System > Funktionen** stellen Systemadministratoren (Rolle
`admin` oder Benutzerverwaltung für alle) jede Funktion auf **Für alle**, **Nur
Admins** oder **Aus**. «Nur Admins» eignet sich zum Ausprobieren: nur
Systemadministratoren sehen und nutzen die Funktion, alle anderen erhalten `403`.
Benachrichtigungen per Mail kennen nur «Für alle» und «Aus». Standardmässig ist
alles für alle freigegeben, bestehende Installationen verhalten sich nach dem
Update also unverändert; einzig die neue Lagerplanung (`camp`) steht auf «Nur
Admins», bis ein Systemadministrator sie freigibt. Gespeichert wird pro Funktion als `app_settings`-Eintrag
`features.<id>` (`true`, `admin` oder `false`; die API liefert `true`, `"admin"`
oder `false`); andere offene Browser übernehmen Änderungen sofort per WebSocket.

| Funktion | Wirkung wenn ausgeschaltet |
| --- | --- |
| Mail-Versand (`mail`) | Mail-Composer, Mailvorlagen, Mail-Entwürfe und Versandverlauf gesperrt |
| Benachrichtigungen per Mail (`notification_mail`) | Benachrichtigungen kommen nur noch im Browser/in der App an |
| Anmeldeformulare (`forms`) | Formulare, Formularvorlagen und öffentliche Formularseiten gesperrt; Events werden ohne Formular veröffentlicht |
| Ideenkiste (`idea_box`) | Ideenkiste und Übernahme in Programmpunkte gesperrt |
| Website-Veröffentlichung (`event_publication`) | Event-Vorlagen und Veröffentlichung auf WordPress gesperrt |
| Teilen und Gastlinks (`sharing`) | Lese- und Gastlinks gesperrt, auch bereits verschickte |
| Lagerplanung (`camp`) | Pfeil neben dem Titel verschwindet, `/camp` leitet zur Startseite, die `/camps`-API ist gesperrt |

Der Server lehnt Anfragen ausgeschalteter Funktionen zentral mit `403` ab, auch
für Admins (bei «Nur Admins» alle ausser Systemadministratoren); die Zuordnung der Routen steht in
[features.cpp](../backend/src/utils/features.cpp). Daten werden dabei nicht
gelöscht und sind nach dem Einschalten wieder da. Hintergrundabgleiche (z. B.
das Löschen eines Website-Events beim Löschen einer Aktivität oder der
Website-Abgleich im Import) laufen unabhängig vom Schalter weiter.

Stufen (Abteilungen) sind nicht fest vorgegeben: Systemadministratoren legen sie
unter **Admin > Stufen & Rollen** mit Name, Farbe und optionaler MiData-Gruppe an,
benennen sie um oder löschen sie (Aktivitäten und Benutzer werden dabei
übertragen oder gelöscht). Nur die Standardstufe `Allgemein` bleibt bestehen.

Integrationstest gegen einen wegwerfbaren Debug-Stack:

```bash
DPW_API_BASE_URL=http://127.0.0.1:<frontend-port>/api node --test scripts/api-feature-tests.mjs
```

## Zentrale Cron-Jobs

Das Backend registriert wiederkehrende Serveraufgaben in `CronScheduler` und startet
den Scheduler erst nach erfolgreichem HTTP-Listen. Unter **System > Cron-Jobs** koennen
Systemadministratoren (`admin` oder `user_role_scope = all`) Jobs einsehen, pausieren
und fortsetzen. Die API ist `GET /admin/cron-jobs` und
`PUT /admin/cron-jobs/:id` mit `{"enabled":false}` bzw. `{"enabled":true}`.

Die aktuell registrierten Jobs und ihre Standardintervalle stehen in der
geprueften README-Referenz, einschliesslich `activity-reminders`. Dazu gehoeren
Audit-Aufbewahrung, abgelaufene Aktivitaetsbenachrichtigungen und permanentes
Loeschen von seit mehr als 90 Tagen im Papierkorb liegenden Aktivitaeten.
Die DB-View `active_notifications` filtert abgelaufene Eintraege bei
Lesen, Gelesen-Markierung und Push-Abfragen sofort aus; physisches Loeschen erfolgt
nur noch im zentralen Job. Browser-Autosave, Wartungsstatus-Polling und bedarfsabhaengige
MiData-/Wetterabfragen bleiben unveraendert; sie sind keine serverweiten Cron-Jobs.

Neue Jobs werden zentral in `backend/src/main.cpp` mit einem eindeutigen Namen,
Callback und einem Intervall von **1, 5, 15, 30, 60 oder 1440 Minuten** registriert.
Es gibt keine leeren Platzhalterjobs fuer ungenutzte Intervalle. Jeder Job laeuft
einmal beim Start und danach mit festem monotonem Intervall (taeglich = 24 Stunden,
nicht lokale Mitternacht). Bei Verspaetungen wird nur einmal nachgeholt; ausgelassene
Intervalle werden gezaehlt. Jobs laufen seriell in einem separaten Worker, nicht
auf dem HTTP-/WebSocket-Thread. Fehler eines Jobs stoppen andere Jobs nicht.
Eigene DB-Verbindungen ohne Schema-Sync nutzen 5 Sekunden Verbindungs-/Lock-Timeout
und 30 Sekunden Statement-Timeout.

Das Panel aktualisiert alle 10 Sekunden und zeigt naechsten Lauf, letzten Start,
Ende, Erfolg, Dauer, Fehler und verpasste Intervalle. Nach 5 Sekunden Verspaetung
wird ein Job als ueberfaellig markiert, auch wenn ein vorheriger Lauf noch laeuft.
Fehlerdetails werden im Backend als `[cron]` geloggt, nicht als rohe DB-Fehler an
den Browser geliefert. Pausieren bricht einen laufenden Job nicht ab; Fortsetzen
plant einen sofortigen Lauf ohne Wiederholung der pausierten Intervalle.

Scheduler, Pausen und Statistiken sind **pro Backend-Prozess** und werden beim
Neustart zurueckgesetzt; die Startzeit wird im Panel angezeigt. Es gibt keine
persistente Run-Historie oder verteilte Leader-Wahl. Die aktuellen Loeschjobs sind
idempotent, aber neue nicht-idempotente Jobs benoetigen bei mehreren Backend-Replikas
zusaetzliche DB-seitige Koordination. Beim Ende des HTTP-Loops wird der Worker
gestoppt und ein laufender Callback vor dem Zerstoeren seiner Abhaengigkeiten beendet.

Nach einem Neustart sind alle Jobs wieder aktiviert; Pausieren setzt insbesondere
die automatische Aufbewahrungs-/Loeschfrist aus. Quelle:
[Scheduler](../backend/src/infra/cron_scheduler.cpp).

Regressionstests fuer die sofortige Benachrichtigungsfilterung:
`psql -v ON_ERROR_STOP=1 -f backend/tests/test_cron_notifications.sql`
gegen eine mit `db/init.sql` initialisierte Testdatenbank ausfuehren.
Die Testdaten werden innerhalb einer Transaktion vollstaendig zurueckgerollt.
## Aktivitaetserinnerungen

Die Kategorie `activity_reminder` erinnert registrierte Benutzer an kommende Aktivitaeten
ihrer aktuellen Stufe, sofern sie Lesezugriff und das Abonnement im Profil aktiviert haben.
Vorlaufoptionen und Standard fuer neue/bisherige Benutzer stehen in der
README-Referenz. Datum/Startzeit werden in `Europe/Zurich` interpretiert; der Vorlauf
ist eine verstrichene Stundenzahl, auch ueber Sommerzeitwechsel.

Verspaetete Durchlaeufe holen faellige Erinnerungen bis zum Beginn nach, einschliesslich
spaet angelegter Aktivitaeten und neu zugeordneter Benutzer. Eine geaenderte Vorlaufzeit gilt
fuer noch nicht ausgestellte Erinnerungen, nicht als erneuter Versand einer bereits
ausgestellten Erinnerung. Der transaktionale DB-Ledger verhindert doppelte In-App-Meldungen
bei parallelen Prozessen, Neustarts und geloeschten/gelesenen Meldungen. Datum, Startzeit,
Stufe und Loeschen/Wiederherstellen erzeugen eine neue Terminrevision und entfernen alte
In-App-Erinnerungen; reine Titel-/Programmaenderungen loesen keinen erneuten Versand aus.

In-App-Meldungen werden bis zur bestehenden Aktivitaetsbenachrichtigungs-Ablaufgrenze
(Folgetag um Mitternacht) gespeichert. Browser/App/Web-Push respektieren den
Kanal-Schalter; fehlgeschlagene Push-Zustellungen werden mit persistenter Fuenf-Minuten-Lease
bis zum Beginn erneut versucht (maximal 20 Empfaenger pro Durchlauf). Externe Zustellung
ist mindestens einmal: ein Absturz nach dem Senden kann eine Wiederholung verursachen,
wobei die Browser-Notification-ID denselben Hinweis ersetzt. Bereits zugestellte externe
Meldungen koennen bei spaeterer Absage nicht zurueckgezogen werden. Automatische E-Mails
werden nicht versendet: der bestehende Mail-Pfad benoetigt ein delegiertes Benutzer-Token.
`DPW_PUBLIC_URL` muss fuer Aktivitaetslinks konfiguriert sein.
Ein fehlender Wert fuehrt zu einem expliziten Cron-Fehler, nicht zu erfolgreichen
Erinnerungen mit ungueltigen Links. Browser-Abonnement/Berechtigung und HTTPS
bleiben fuer Push erforderlich.

Der zentrale CronScheduler fuehrt `activity-reminders` beim Serverstart und im
registrierten Intervall aus;
er ist im System-Bereich sichtbar und pausierbar. Der Job verwendet eine eigene DB-Verbindung
mit begrenzten Verbindungs-, Statement- und Lock-Timeouts. Push laeuft im Worker; WebSocket-
Zustellung wird auf den HTTP-Loop verschoben und prueft dort erneut Terminrevision, aktuellen
Stufenzugriff und Einstellungen. Es gibt keinen zweiten Scheduler.

SQL-Regressionen (in einer Testdatenbank; alle Fixtures werden zurueckgerollt):

```bash
psql -v ON_ERROR_STOP=1 -U activities_user -d activities -f backend/tests/test_activity_reminders.sql
```

Quellen: [Erinnerungsjob](../backend/src/infra/activity_reminders.cpp),
[DB-Zustellung](../backend/src/db/db_notifications.cpp),
[SQL-Regressionen](../backend/tests/test_activity_reminders.sql).

## Role Permissions

Jede Rolle hat folgende Berechtigungen, jeweils mit einem Scope-Level (`none`, `own`, `own_dept`, `same_dept`, `all`):

| Permission | Beschreibung | Scopes |
|---|---|---|
| `activity_read_scope` | Aktivitaeten lesen/anzeigen | none / same_dept / all |
| `activity_create_scope` | Neue Aktivitaeten erstellen | none / own_dept / all |
| `activity_edit_scope` | Aktivitaeten bearbeiten und loeschen | none / own / same_dept / all |
| `mail_send_scope` | Mails versenden | none / own / same_dept / all |
| `mail_templates_scope` | Mail-Vorlagen verwalten | none / own_dept / all |
| `form_scope` | Formulare erstellen und verwalten | none / own / same_dept / all |
| `form_templates_scope` | Formular-Vorlagen verwalten | none / own_dept / all |
| `event_templates_scope` | Event-Vorlagen verwalten | none / own_dept / all |
| `event_publish_scope` | Events auf WordPress publizieren | none / own / own_dept / all |
| `user_dept_scope` | Benutzer-Abteilung aendern | none / own / own_dept / all |
| `user_role_scope` | Benutzer-Rolle aendern | none / own / own_dept / all |
| `locations_manage_scope` | Vordefinierte Standorte verwalten | none / all |
| `materials_manage_scope` | Vordefinierte Material-Verantwortliche verwalten | none / all |
| `ideenkiste_scope` | Ideenkiste lesen | none / own_dept / all |
| `ideenkiste_add_scope` | Ideen hinzufuegen | none / own_dept / all |
| `ideenkiste_delete_scope` | Ideen loeschen | none / own_dept / all |

Zusaetzlich gibt es Cross-Department-Zugriff (`role_dept_access`) um Rollen Lese-/Schreibzugriff auf andere Abteilungen zu geben.

Weitere Regeln, die das Backend unabhängig von der UI erzwingt:

- Die Rolle `admin` hat immer alle Berechtigungen; der Schema-Sync setzt ihre
  Zeile in `role_permissions` bei jedem Start auf `all`.
- Benutzerverwaltung: Ohne Admin-Rolle lassen sich nur Benutzer mit einer
  tieferen Rolle (Reihenfolge unter «Stufen & Rollen») bearbeiten oder löschen,
  nie Admins oder gleichrangige Rollen. Die eigene Rolle ist nicht änderbar; die
  Stufe ändert sich nur mit `user_dept_scope` `all` (bzw. `own` für sich selbst)
  oder mit `own_dept` hin zur eigenen Stufe.
- Als verantwortlich eingetragene Benutzer sehen die Aktivität auch in einer
  fremden Stufe.
- Mail-Entwürfe brauchen `mail_send_scope` für die jeweilige Aktivität,
  Formular-Entwürfe, -Antworten und die einzelnen Antworten in der Statistik
  `form_scope`. Lesende sehen in der Statistik nur die Anzahlen.
- Jede lesbare Aktivität hat einen Share-Link; widerrufen kann ihn nur, wer die
  Aktivität bearbeiten darf.
Aktivitäten ohne Stufe können nur mit dem Erstellungs-Scope `all` angelegt
werden; für `own_dept` oder einen stufenübergreifenden Schreibzugriff muss die
Zielstufe angegeben werden.

## MiData Integration

Für die aktuelle Kinderanzahl pro Aktivität kann DPW MiData abfragen.

Voraussetzungen:

1. Im Backend muss `DPW_CONFIG_ENCRYPTION_KEY` gesetzt sein (für verschlüsselte Secret-Speicherung).
2. In der Admin-Ansicht unter `Administration -> System` die Settings setzen:
   - `midata.api_key` (Secret)
   - `midata.api_url_template` (optional)
   - `midata.api_timeout_ms` (optional)
3. Pro Stufe in der Admin-Ansicht eine MiData-Gruppen-ID hinterlegen.

Hinweise:

1. Ohne Gruppen-ID oder API-Key bleibt der MiData-Wert leer (`Nicht konfiguriert`).
2. Teilnehmerrollen werden anhand der verknüpften MiData-Rollen erkannt: Biber, Wolf,
   Leitwolf, Pfadi, Leitpfadi, Pio, Rover und Teilnehmer. Leitungs- und Verwaltungsrollen
   allein werden nicht mitgezählt; Rollen anderer Gruppen werden ignoriert.
3. Jede Person wird höchstens einmal gezählt. Explizit leere Rollenlisten werden wie
   bisher mitgezählt. Fehlende Rollendetails werden als Fehler angezeigt, nicht als
   scheinbar erfolgreiche Kinderanzahl von null.

### Wettervorhersage

Für Termine innerhalb der nächsten acht Tage lädt DPW den neuesten verfügbaren
MeteoSwiss-Vorhersagelauf mit stündlichen Temperatur- und Niederschlagsdaten.
Noch leere Tagesdateien werden übersprungen; Downloads werden zehn Minuten
zwischengespeichert. Die Detailansicht wartet bis zu 30 Sekunden auf die erste Abfrage.
Bei hinterlegtem Wetterort werden Quellen- oder Zuordnungsfehler angezeigt,
statt einen saisonalen Durchschnitt als vermeintliche Vorhersage auszugeben.
Ohne gespeicherten Wetterort wird kein Wetterfehler angezeigt; vorhandene
Wetter-Snapshots vergangener Aktivitäten bleiben sichtbar. Saisonale
Durchschnittswerte werden nur für Termine ausserhalb des Vorhersagehorizonts verwendet.

### Runtime-Konfiguration (Admin)

Ein Grossteil der Integrations-Settings kann direkt in der Web-App gepflegt werden.

- Secrets werden verschlüsselt in der DB gespeichert (pgcrypto); die
  Admin-Settings-API gibt keine gespeicherten Secret-Werte im Klartext zurueck.
- Nicht-sensitive Werte (z. B. Timeouts) dürfen lesbar sein.
- Laufzeit liest aus der DB; gesetzte ENV-Werte haben Prioritaet und sperren das entsprechende Feld.
- Falls ENV gesetzt ist, werden diese Werte beim Backend-Start in die DB importiert und dort synchron gehalten.
- Standardwerte werden bereits über `db/init.sql` in `app_settings` gesetzt und können danach über Admin oder ENV-Import überschrieben werden.

Wichtige ENV-Variablen:

- Pflicht via `.env`: `DPW_CONFIG_ENCRYPTION_KEY`.
- `DPW_VAPID_PUBLIC_KEY` und `DPW_VAPID_PRIVATE_KEY` werden automatisch erzeugt
  oder per `.env` vorgegeben; sie sind im Admin-Settings-Editor nicht editierbar.
  `DPW_VAPID_SUBJECT` ist via `.env` oder Admin/Setup pflegbar.
- Optional via `.env` (Prioritaet zur Laufzeit und Import beim Start):
  `AZURE_TENANT_ID`, `AZURE_CLIENT_ID`, `AZURE_CLIENT_SECRET`,
  `MIDATA_API_KEY`, `MIDATA_API_URL_TEMPLATE`, `MIDATA_API_TIMEOUT_MS`,
  `DPW_WP_URL`, `DPW_WP_USER`, `DPW_WP_APP_PASSWORD`.

Falls Azure-Werte nicht in `.env` gesetzt sind, steht ein Initial-Setup ohne Login bereit:

- `GET /api/setup/auth-config` (Status)
- `POST /api/setup/auth-config` (tenant_id, client_id, client_secret, contact_email)

Das Setup bleibt erforderlich, bis auch eine echte Kontaktadresse gesetzt ist.
Nur fehlende Felder koennen ohne Anmeldung gesetzt werden; eine fertige
Konfiguration laesst sich dort nicht ueberschreiben. Entfernen einer ENV
loescht ihren zuvor importierten DB-Wert nicht. Die vollstaendige Variablenliste
steht in [.env.example](../.env.example), die Aufloesung in
[app_config.cpp](../backend/src/infra/app_config.cpp).

### Anmeldung und Wiederherstellung

- Eine bestehende Microsoft-Anmeldung wird beim Start ohne Popup wiederhergestellt.
  Falls eine erneute Interaktion erforderlich ist, erscheint ein Hinweis zur Anmeldung.
- Die Abmeldung beendet die lokale DPW-Sitzung, nicht die Microsoft-Sitzung im Browser.
  Nach dem Abmelden ist eine ausdrückliche erneute Anmeldung erforderlich.
- Ist der Setup-Status vorübergehend nicht erreichbar, kann die Prüfung auf der
  Setup-Seite erneut gestartet werden, ohne eine neue Konfiguration zu speichern.
- Das Backend prüft unter anderem die Gültigkeitsdauer und die Signatur der
  Microsoft-ID-Tokens. Signaturschlüssel werden pro Tenant zwischengespeichert;
  fehlgeschlagene oder ungültige Antworten werden nicht übernommen.
- Abgelehnte Tokens beantwortet das Backend nur mit **Nicht autorisiert**; der
  Grund (z. B. abgelaufen, falscher Tenant oder Client) steht im Backend-Log als
  `[auth] token rejected: …` (`make logs-backend` bzw. `docker compose logs backend`).
- Interne Aktivitätszugriffe und Echtzeitmeldungen berücksichtigen den lokalen
  Benutzer und seine Rollen- und Stufenberechtigungen.

### Aktivitäten extern teilen

Ein Freigabelink `/shared/<token>` öffnet genau die geteilte Aktivität ohne
Anmeldung in einer öffentlichen Leseansicht. Der Link sollte nur an die
vorgesehenen Empfänger weitergegeben werden. Interne Freigabelinks können nur
für lesbare Aktivitäten abgerufen, erstellt oder widerrufen werden; nach dem
Widerruf ist der bisherige öffentliche Link nicht mehr gültig. Öffentliche
Anmeldeformulare bleiben unabhängig davon ohne Anmeldung erreichbar.

## Impressum und Datenschutzhinweise

`/impressum` und `/datenschutz` sind öffentliche Routen und von den
Anmelde-, Freigabe- und Formularseiten erreichbar; sie werden nicht in der
angemeldeten App angezeigt. Die Hinweise beschreiben
DPWeb-Datenflüsse aus dem Quellcode, darunter die öffentliche Anzeige von
Freigaben, Formularantworten einschliesslich gespeicherter IP-/User-Agent-Daten,
Mailinhalte, das Audit-Log, die automatische endgültige Löschung von Aktivitäten
aus dem Papierkorb nach 90 Tagen und konfigurierte externe Dienste. Die
Standardfrist des Audit-Logs beträgt 14 Tage und ist administrativ einstellbar.
Die Datenschutzhinweise enthalten zudem die von der Betreiberin bestätigten
Angaben zu Schweizer Servern/Datenbanken, möglichen Drittlandübermittlungen und
den genannten Übermittlungsgarantien sowie die aufgeführten Betroffenenrechte.

Die rechtlichen Angaben dieser Instanz beruhen auf den von der Betreiberin
bestätigten Kontaktdaten und dem bestätigten Hosting in der Schweiz. Bei
anderen Installationen müssen Betreibername, Kontakt und Hosting-Angaben sowie
die tatsächlich aktivierten Integrationen vor einer öffentlichen Nutzung
angepasst und durch die verantwortliche Stelle geprüft werden. Der Quellcode
legt die Aufbewahrung von Hosting-Logs und Sicherungskopien nicht fest.

### Aktivitäten extern bearbeiten

Bearbeiter mit regulärem Schreibzugriff auf eine Aktivität öffnen in der
Aktivitätsansicht **Teilen** und wählen dort standardmäßig den öffentlichen
Leselink oder ausdrücklich den Gast-Editierlink. Nur die Gast-Auswahl bietet
Erstellen, Laufzeitkonfiguration und Widerruf an; Leselinks bleiben davon
unabhängig.
Gäste öffnen `/guest-edit#<token>` ohne Anmeldung. Der Token steht im
URL-Fragment und wird daher nicht als HTTP-Pfad oder Referrer übertragen; das
Backend speichert nur seinen SHA-256-Hash. Pro Aktivität ist ein Gastlink
gleichzeitig gültig. Ein neu erstellter Link ersetzt den vorherigen.

Die Laufzeit ist standardmäßig **7 Tage**. Im Teilen-Dialog kann eine ganze Zahl
zwischen **1** und der konfigurierten Höchstlaufzeit eingegeben werden.
`DPW_GUEST_EDIT_MAX_DAYS` setzt diese Grenze per ENV; ohne ENV ist sie unter
**System > Einstellungen > Allgemein > Maximale Gastlink-Gültigkeit (Tage)**
pflegbar. Der Standardwert ist **30 Tage**, der erlaubte Bereich **1 bis 30**.
Eine gesetzte ENV hat Vorrang und sperrt das Admin-Feld. Das Backend erzwingt
die Grenze bei jeder Linkerstellung. Wird sie geändert oder gesenkt, behalten
bereits ausgestellte Links ihr bisheriges Ablaufdatum; die neue Grenze gilt
nur für neue Links. Das Backend prüft den Token und den Ablaufzeitpunkt bei
jeder Gast-Lese- und Schreiboperation. Widerruf oder Ablauf sperren auch
Datei- und Bildzugriffe. Die Gastansicht verwendet dieselben Bearbeitungsfelder
und Rich-Text-/Bildfunktionen wie der normale Aktivitätseditor und bietet eine
Sprungnavigation durch die freigegebenen Bereiche. Änderungen werden wie im
normalen Editor automatisch gespeichert. Der Gast darf den Inhalt ab
**Roter Faden** bearbeiten: Programmpunkte samt formatierten Beschreibungen und
Bildern, Material, Teilnehmermaterial, Sicherheitskonzept, Ziel,
Schlechtwetter-Information und Anhänge. Aktivitätstitel, Datum/Uhrzeit, Ort,
Verantwortliche, Abteilung und Teilnehmerschätzung bleiben unverändert und
werden nicht als bearbeitbare Felder angeboten. Nicht zum Gastzugriff gehörende
Statistiken und Wetter-Einstellungen werden ausgeblendet. Formulare und
Veröffentlichungen stehen Gästen weder in der Oberfläche noch über die Gast-API
zur Verfügung.
Schreibvorgänge prüfen die letzte Änderungszeit; bei konkurrierenden Änderungen
muss der Gast neu laden, statt neuere Daten zu überschreiben.
Gäste nehmen außerdem am selben Feld-Locking wie angemeldete Bearbeiter und
andere Gäste teil. Lock-Zustände und -Ereignisse sind für Gäste auf die
freigegebenen Bereiche beschränkt; die Aktivitätsmetadaten bleiben davon
ausgeschlossen. Die Personensuche ist auf Personen begrenzt, die der Aktivität
oder ihren Programm-/Material-Zuweisungen bereits zugeordnet sind, und liefert
nur ID und Anzeigename. Sie verwendet denselben Gasttoken- und Ablaufcheck.

Gastlinks sind getrennt von öffentlichen Lese-Freigaben unter
`/shared/<token>` gespeichert und ändern deren Verhalten nicht. Der Gasttoken
wird ausschließlich über den `X-Guest-Edit-Token`-Header an die eigens
beschränkten Endpunkte gesendet; reguläre Bearbeitungs-, Formular- und
Veröffentlichungsendpunkte akzeptieren ihn nicht. Antworten mit Gastdaten
werden nicht zwischengespeichert.

## Lagerplanung (Camp)

Die Lagerplanung ist Teil desselben Frontends und Backends
([handlers/camps.cpp](../backend/src/handlers/camps.cpp),
[pages/camp/](../frontend/src/pages/camp/)).

**Erreichbarkeit.** Die Lagerplanung liegt unter `/camp` auf demselben Host;
es braucht weder DNS-Eintrag noch zusätzliche Redirect-URI. Der Pfeil neben dem
Titel öffnet ein Menü mit **DPWeb** und **Lager**; in der Lagerplanung heisst
der Titel «Lager» ([AppSwitcher.vue](../frontend/src/components/AppSwitcher.vue)).
Standardmässig ist die Lagerplanung nur für Systemadministratoren sichtbar;
unter [Funktionen](#funktionen-ein--und-ausschalten) (`camp`) geben sie sie für
alle frei oder schalten sie aus. Eine eigene
Subdomain ist für später vorgesehen.

**Rechte.** Pro Lager gibt es die Rollen *Lagerleitung* (alles inkl.
Lagerinfos, Abschnitte, Blockarten, Status, Team, Lager löschen),
*Leiter\*in* (Programm, Blöcke, Tagesverantwortliche, Material) und *Gast*
(nur lesen). Wer ein Lager erstellt, wird Lagerleitung; ein Lager behält
mindestens eine Lagerleitung. Benutzer der dem Lager zugeordneten Stufe sehen
es als Gast, Systemadministratoren verwalten alle Lager. Die DPWeb-Rollenrechte
gelten in der Lagerplanung nicht. Alle Prüfungen erfolgen im Backend.

**Daten.** Tabellen `camps`, `camp_members`, `camp_periods`, `camp_categories`,
`camp_progress_labels`, `camp_activities`, `camp_activity_responsibles`,
`camp_schedule_entries`, `camp_day_responsibles`, `camp_material_lists`,
`camp_material_items`, `camp_posts`, `camp_post_images` in
[init.sql](../db/init.sql). Zeitpunkte von Blöcken sind
Minuten ab Beginn des Lagerabschnitts; verschiebt man einen Abschnitt, wandern
die Blöcke mit. Ein neues Lager erhält die Blockarten ES/LA/LP/LS, drei Status
und die Listen *Packliste* und *Einkauf*. Löschen eines Lagers löscht alle
zugehörigen Daten; eine Blockart in Gebrauch lässt sich nicht löschen.
Bestehende DPWeb-Daten werden nicht verändert.

**Lagerdraht.** Pro Tag eines Lagerabschnitts gibt es genau einen Lagerdraht
(`camp_posts.kind = 'draht'`) mit Titel, Textabschnitten und Bildergalerien
(Spalte `blocks`, JSON). Der Text wird wie die Programmbeschreibung einer
Aktivität formatiert (fett, kursiv, Zwischentitel, Zitat, Listen, Links) und
beim Anzeigen bereinigt. Dazu kommen beliebig viele Instagram-Posts
(`kind = 'instagram'`): Caption bis 2200 Zeichen und 30 Hashtags, Karussell bis
10 Bilder, mit Vorschau, «Caption kopieren» und Bilder-Download. Ein Lagerdraht
hat bis zu 30 Bilder (PNG, JPEG, GIF oder WebP bis 10 MiB, wie Programmbilder).
Bilder liegen in der Datenbank und sind nur mit Zugriff auf das Lager abrufbar;
Gäste lesen mit. Der Lagerdraht hat ein optionales Vorschaubild
(`cover_image_id`, sonst das erste Galeriebild).

**Lagerdraht auf der Website.** Ist die WordPress-Anbindung konfiguriert und
die Website-Veröffentlichung eingeschaltet, veröffentlicht das Lagerteam einen
Lagerdraht mit **Veröffentlichen** (gleiche Begriffe und Icons wie bei
Aktivitäten) sofort als WordPress-Beitrag in
der Kategorie aus **Admin > System > Lagerdraht-Kategorie** (`wp.blog_category`,
Standard «Lagerdraht», wird bei Bedarf angelegt). Titel und Vorschaubild
(`featured_media`) kommen aus dem Lagerdraht, Bilder werden einmal in die
Mediathek geladen und als Galerie eingebunden; der Text wird serverseitig auf die
Tags des Editors reduziert ([camp_website.cpp](../backend/src/utils/camp_website.cpp)).
Die Übertragung läuft im Hintergrund mit eigener Datenbankverbindung
(`camp_posts.wp_status`: `pending`, `published` oder `failed` mit `wp_error`).
Nach Änderungen zeigt DPWeb «noch nicht aktualisiert»; **Aktualisieren**
überschreibt denselben Beitrag (wurde er in WordPress gelöscht, entsteht ein
neuer). **Löschen** und das Löschen des Lagerdrahts verschieben den Beitrag in
den WordPress-Papierkorb. **Planen** veröffentlicht zeitgesteuert: DPWeb schickt den Beitrag sofort
als geplanten WordPress-Beitrag (`status: future`, `date_gmt`), WordPress schaltet
ihn zum gewählten Zeitpunkt selbst frei (`camp_posts.wp_publish_at`). Bis dahin
zeigt DPWeb «Geplant (WP)»; **Aktualisieren** behält den Zeitpunkt, **Jetzt
veröffentlichen** schaltet sofort frei. Endpunkte: `PUT`/`DELETE
/camps/:id/posts/:pid/website`; der `PUT`-Body `{"publish_at": "<ISO-Zeit>"}`
plant (mindestens eine Minute in der Zukunft), `{"publish_at": null}`
veröffentlicht sofort, ohne `publish_at` bleibt ein geplanter Zeitpunkt.
Direktes Posten auf Instagram/Facebook ist vorbereitet, aber noch nicht
angebunden; die Oberfläche zeigt «Noch nicht verfügbar».


**Live-Updates und Audit.** Änderungen senden `camp_changed` per WebSocket an
Team, Stufe und Administratoren; offene Lager laden neu. Alle Änderungen
erscheinen im Audit Log als *Lager…*.

**Noch nicht enthalten** (gegenüber eCamp): PDF-Druck, Einladungen per Mail an
Personen ohne DPWeb-Konto, Checklisten (J+S), Kommentare, Kopieren von Lagern
und Vorlagen.

## Redis Cache (optional)

Das Backend kann API-Responses in Redis cachen, um wiederholte Lese-Anfragen zu beschleunigen.

Aktivierung:

1. In Docker Compose ist ein `redis` Service bereits hinterlegt.
2. Redis- und SQL-Verbindungswerte sind fest in den Docker-Compose-Dateien definiert (keine `.env`-Anpassung nötig).

Verhalten:

1. Ohne `REDIS_HOST` ist das Backend-Caching deaktiviert; nicht erfolgreiche
   Cache-Abfragen fallen auf Datenbankabfragen zurueck. Die mitgelieferten
   Compose-Dateien warten beim Start jedoch auf einen gesunden Redis-Service.
2. Schreiboperationen heben betroffene Cache-Bereiche per Versions-Invalidierung auf.
3. Die Response-TTL wird per `DPW_CACHE_TTL_SECONDS` gesetzt (Wert in Compose).
   Lokale Versionsabfragen verwenden `DPW_CACHE_VERSION_TTL_MS`; gesetzte Werte
   bestimmen die zusaetzliche Cache-Verzoegerung, nicht ein festes
   "wenige Sekunden"-Versprechen. Quelle: [Cache](../backend/src/infra/cache.cpp).
