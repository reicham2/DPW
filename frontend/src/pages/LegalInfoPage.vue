<template>
	<PublicPageLayout :label="title">
		<article class="legal-document">
			<h1>{{ title }}</h1>

			<template v-if="kind === 'impressum'">
				<section>
					<h2>Betreiberin</h2>
					<p>
						Pfadi Hünenberg (Pfadi Hü)<br />
						Rigistrasse 1<br />
						6331 Hünenberg<br />
						Schweiz
					</p>
					<p>
						E-Mail:
						<a href="mailto:al@pfadihue.ch">al@pfadihue.ch</a>
					</p>
				</section>

				<section>
					<h2>Inhalt und Kontakt</h2>
					<p>
						DPWeb unterstützt die Planung von Pfadiaktivitäten und stellt
						Funktionen für öffentliche Aktivitätsfreigaben und Formulare bereit.
						Anfragen zur Anwendung kannst du an die oben genannte Kontaktadresse
						richten.
					</p>
				</section>
			</template>

			<template v-else>
				<p class="legal-meta">Stand: 4. Dezember 2026</p>

				<section>
					<h2>Verantwortliche Stelle</h2>
					<p>
						Verantwortlich für die Datenbearbeitung in DPWeb im Sinne des
						Schweizer Datenschutzgesetzes (DSG) ist:
					</p>
					<p>
						Pfadi Hünenberg (Pfadi Hü)<br />
						Rigistrasse 1<br />
						6331 Hünenberg<br />
						Schweiz<br />
						<a href="mailto:al@pfadihue.ch">al@pfadihue.ch</a>
					</p>
					<p>
						DPWeb richtet sich an Leitende, Mitglieder und Eltern der Pfadi
						Hünenberg in der Schweiz. Massgebend ist das Schweizer
						Datenschutzgesetz.
					</p>
				</section>

				<section>
					<h2>Zwecke der Bearbeitung</h2>
					<p>Wir bearbeiten Personendaten in DPWeb nur für folgende Zwecke:</p>
					<ul>
						<li>
							Planung, Durchführung und Auswertung von Pfadiaktivitäten,
							einschliesslich Programm, Material, Sicherheitskonzept und
							Verantwortlichkeiten
						</li>
						<li>
							Verwaltung der Benutzerkonten, Rollen und Berechtigungen der
							Leitenden
						</li>
						<li>
							Durchführung von An- und Abmeldungen zu Aktivitäten und Lagern
							über öffentliche Formulare
						</li>
						<li>
							Kommunikation mit Teilnehmenden und Eltern per E-Mail sowie
							Benachrichtigungen der Leitenden
						</li>
						<li>
							Veröffentlichung von Aktivitäten auf unserer Website und Teilen
							von Aktivitäten über Links
						</li>
						<li>
							Betrieb, Sicherheit und Missbrauchsschutz der Anwendung sowie
							Fehlerbehebung
						</li>
					</ul>
				</section>

				<section>
					<h2>Welche Daten DPWeb verarbeitet</h2>
					<p>
						DPWeb dient der Planung und Verwaltung von Aktivitäten. Dazu gehören
						Benutzerangaben wie Microsoft-Kennung, E-Mail-Adresse und Anzeigename,
						sowie Aktivitäts-, Programm-, Verantwortlichkeits- und Materialangaben,
						Notizen, Anhänge, eingefügte Bilder, Orte und Wetterangaben.
						Benutzerkonten enthalten zusätzlich Rollen, Abteilungen und
						Einstellungen für die Nutzung und Benachrichtigungen. DPWeb speichert
						auch Formular- und Mailvorlagen, Mailentwürfe und Protokolle
						gesendeter E-Mails mit Absender, Empfängern, Betreff, Inhalt und
						Versandzeitpunkt. In-App-Benachrichtigungen enthalten Titel, Nachricht
						und gegebenenfalls einen Link zur Aktivität. Ideen in der Ideenkiste
						und importierte Aktivitätslisten werden mit den darin enthaltenen
						Angaben gespeichert.
					</p>
					<p>
						Für die Rechtschreibprüfung werden Texte an einen von uns selbst
						betriebenen LanguageTool-Dienst auf unserem Server übermittelt; die
						Texte verlassen dabei unsere Infrastruktur nicht. Wörter, die du
						deinem persönlichen Wörterbuch hinzufügst, werden mit deinem
						Benutzerkonto gespeichert.
					</p>
					<p>
						Bei einer öffentlichen Formularantwort speichert DPWeb die eingegebenen
						Antworten und den Absendezeitpunkt. Zusätzlich werden, sofern vom
						Webserver mitgeliefert, die IP-Adresse aus dem Header «X-Real-IP» und
						der Browser-User-Agent erfasst. Diese dienen dem Schutz vor
						missbräuchlichen oder automatisierten Mehrfacheinsendungen. Bitte
						übermittle nur Angaben, die für das jeweilige Formular erforderlich
						sind.
					</p>
					<p>
						Bei angemeldeten Benutzern protokolliert das Audit-Log bestimmte
						Änderungen mit Benutzerkennung, Zeitpunkt, Aktion und begrenzten
						Metadaten. Es enthält keine vollständigen Formularantworten oder
						Nachrichteninhalte. Die Standard-Aufbewahrungsdauer beträgt 14 Tage
						und kann durch Administratoren angepasst werden.
					</p>
				</section>

				<section>
					<h2>Daten von Kindern und besonders schützenswerte Daten</h2>
					<p>
						Viele unserer Teilnehmenden sind minderjährig. Anmeldeformulare
						können deshalb Angaben über Kinder und Jugendliche sowie über ihre
						Eltern oder Erziehungsberechtigten enthalten, zum Beispiel Name,
						Kontaktangaben und Erreichbarkeit während einer Aktivität. Sofern ein
						Formular danach fragt, können auch Gesundheitsangaben wie Allergien,
						Unverträglichkeiten oder Medikamente erfasst werden. Solche Angaben
						sind besonders schützenswerte Personendaten. Wir erheben sie nur, wenn
						sie für die sichere Durchführung einer Aktivität nötig sind, und
						machen sie nur den Leitenden zugänglich, die sie dafür benötigen.
					</p>
					<p>
						Anmeldungen von Kindern sollen durch die Eltern oder
						Erziehungsberechtigten oder mit deren Einverständnis erfolgen.
					</p>
				</section>

				<section>
					<h2>Öffentliche Freigaben und Formulare</h2>
					<p>
						Geteilte Aktivitäten sind für alle Personen mit dem Freigabelink ohne
						Anmeldung sichtbar. Das umfasst die für die Aktivität freigegebenen
						Inhalte und Programmbilder. Mit einem zeitlich begrenzten
						Gast-Editierlink können Personen ohne Konto bestimmte Inhalte einer
						Aktivität bearbeiten; sie sehen dabei auch die Anzeigenamen der
						Personen, die der Aktivität zugeordnet sind. Öffentliche Anmelde- und
						Abmeldeformulare können ebenfalls ohne Anmeldung aufgerufen und
						ausgefüllt werden. Teile Links deshalb nur mit den vorgesehenen
						Empfängerinnen und Empfängern.
					</p>
				</section>

				<section>
					<h2>Empfänger und optionale Dienste</h2>
					<p>
						Auf gespeicherte Aktivitäten und Formularantworten können die
						entsprechend berechtigten DPWeb-Benutzer zugreifen. Microsoft Entra ID
						wird für die Anmeldung verwendet. Die Kontaktsuche fragt über Microsoft
						Graph nach passenden Personen und liest deren Anzeigenamen und
						E-Mail-Adressen. Beim E-Mailversand werden Absender, Empfänger,
						Betreff und Inhalt an Microsoft Graph übermittelt und in den
						gesendeten Elementen des Microsoft-Kontos gespeichert. DPWeb speichert
						zusätzlich ein Protokoll mit Absender, Empfängern, Betreff, Inhalt und
						Versandzeitpunkt.
					</p>
					<p>
						Wenn MiData eingerichtet ist, ruft DPWeb für eine Gruppenabfrage die
						MiData-Mitgliederdaten der Pfadibewegung Schweiz ab und wertet sie für
						eine Kinderzählung aus. DPWeb speichert die ermittelte Zahl bei der
						Aktivität, nicht die MiData-Mitgliederliste. Bei eingerichteter
						WordPress/EventON-Anbindung übermittelt DPWeb für veröffentlichte
						Veranstaltungen Titel, Beschreibung, Beginn, Ende, den
						Veranstaltungstyp und gegebenenfalls den Ort an die konfigurierte
						WordPress-Instanz.
					</p>
					<p>
						Wenn GitHub-Berichte eingerichtet sind, wird ein Fehlerbericht erst
						nach dem Absenden durch die Benutzerin oder den Benutzer als Issue im
						konfigurierten GitHub-Repository erstellt. Er enthält die Beschreibung,
						die aktuelle Anwendungsadresse, Browserangaben und – bei angemeldeten
						Personen – Name und E-Mail-Adresse des Kontos. Erweiterte
						Diagnosedaten wie zuletzt besuchte Ansichten, Interaktionen,
						API-Aufrufe und Fehlermeldungen werden nur übermittelt, wenn vor dem
						Absenden die standardmässig deaktivierte Option aktiviert wird.
					</p>
					<p>
						Für angeforderte Wetterprognosen lädt DPWeb serverseitig öffentliche
						MeteoSwiss-Prognosedaten von <code>geo.admin.ch</code>. Der eingegebene
						Aktivitätsort wird mit den Prognosepunkten abgeglichen; der
						Wetter-Snapshot wird bei der Aktivität gespeichert. Die Anfragen an
						geo.admin.ch laden öffentliche Datensätze und enthalten nicht den
						eingegebenen Aktivitätsort.
					</p>
					<p>
						Während einer Wartung zeigt die Wartungsseite einen Witz des Tages an.
						Dazu ruft dein Browser direkt den Dienst <code>witzapi.de</code> in
						Deutschland auf. Dabei werden technisch bedingt deine IP-Adresse und
						Browserangaben an diesen Anbieter übermittelt. Es werden keine
						weiteren Angaben aus DPWeb gesendet.
					</p>
					<p>
						Wenn du Web-Push aktivierst, speichert DPWeb das Browser-Abonnement
						samt Zustellungsdaten auf dem Server und sendet Mitteilungstext und
						Link an den Push-Dienst deines Browser- bzw. Geräteherstellers (zum
						Beispiel Google, Mozilla, Apple oder Microsoft).
					</p>
					<p>
						Die DPWeb-Instanz wird in der Schweiz von LKlaus Hosting gehostet.
						DPWeb speichert Anwendungsdaten in der für diese Instanz
						eingerichteten Datenbank.
					</p>
				</section>

				<section>
					<h2>Bekanntgabe ins Ausland</h2>
					<p>
						Unsere eigenen Server und Datenbanken befinden sich ausschliesslich in der Schweiz.
						Bei der Nutzung integrierter Dienste von Drittanbietern können
						Personendaten ins Ausland bekanntgegeben werden:
					</p>
					<ul>
						<li>
							Microsoft (Entra ID, Microsoft Graph, E-Mail): EU/EWR und USA
						</li>
						<li>GitHub (Fehlerberichte, nur nach Absenden): USA</li>
						<li>
							Push-Dienste der Browser- und Gerätehersteller (Google, Mozilla,
							Apple, Microsoft): insbesondere USA
						</li>
						<li>witzapi.de (nur Wartungsseite): Deutschland</li>
					</ul>
					<p>
						Für Staaten der EU/des EWR besteht gemäss Bundesrat ein angemessenes
						Datenschutzniveau. Für die USA stützen wir uns auf die Zertifizierung
						der Anbieter unter dem Swiss-U.S. Data Privacy Framework oder auf
						Standardvertragsklauseln (SCC), die in den Vertragsbedingungen der
						Anbieter enthalten sind.
					</p>
				</section>

				<section>
					<h2>Speicherung und Löschung</h2>
					<p>
						Wir bewahren Personendaten nur so lange auf, wie es für die oben
						genannten Zwecke nötig ist. Formularantworten, einschliesslich der
						dazu gespeicherten IP-Adresse und Browserangaben, werden nicht
						automatisch nach einer festen Frist gelöscht. Berechtigte Leitende
						löschen Antworten, sobald sie für die Aktivität nicht mehr benötigt
						werden; beim Löschen des zugehörigen Formulars werden sie ebenfalls
						entfernt.
					</p>
					<p>
						Gelöschte Aktivitäten bleiben zunächst im Papierkorb und können
						wiederhergestellt werden. Sie werden nach 90 Tagen automatisch
						endgültig gelöscht; dabei werden auch die zugehörigen Formulare,
						Antworten, Anhänge, Mailentwürfe und gesendeten E-Mails entfernt.
						Berechtigte Administratoren können Aktivitäten auch vorher endgültig
						löschen. Audit-Einträge werden standardmässig nach 14 Tagen bereinigt;
						die Frist ist durch Administratoren konfigurierbar.
					</p>
					<p>
						Aktivitätsbezogene In-App-Benachrichtigungen werden ab dem Tag nach
						dem Aktivitätsdatum automatisch entfernt. Mail- und Formularentwürfe
						können in DPWeb gelöscht werden; gesendete E-Mail-Protokolle bleiben
						bis zur endgültigen Löschung der zugehörigen Aktivität gespeichert.
					</p>
					<p>
						Für übrige Anwendungsdaten, Serverprotokolle und Sicherungskopien
						legt DPWeb keine feste Frist fest. Ihre Aufbewahrung richtet sich nach
						der Konfiguration dieser Instanz und des Hosting-Anbieters; Daten
						in Sicherungskopien werden mit deren Ablauf überschrieben.
					</p>
				</section>

				<section>
					<h2>Browser-Speicher und Cookies</h2>
					<p>
						Die Microsoft-Anmeldung speichert ihren Token-Cache im lokalen
						Browser-Speicher. DPWeb verwendet den Browser-Speicher ausserdem für
						Einstellungen und Bearbeitungsentwürfe; einzelne Ansichten verwenden
						den Sitzungsspeicher. DPWeb bindet keine externen Analyse- oder
						Marketingdienste ein. Technische Diagnoseinformationen zu Interaktionen,
						API-Aufrufen und Fehlern werden während der Sitzung im Arbeitsspeicher
						gesammelt und nur mit einem ausdrücklich abgesendeten Fehlerbericht
						übermittelt, wenn die Option für erweiterte Diagnosedaten aktiviert
						wurde. Die Microsoft-Anmeldung ist nicht für die Speicherung ihres
						Zustands in Cookies konfiguriert.
					</p>
				</section>

				<section>
					<h2>Rechte der betroffenen Personen</h2>
					<p>Du hast im Rahmen des Schweizer Datenschutzgesetzes folgende Rechte:</p>
					<ul>
						<li>
							Recht auf unentgeltliche Auskunft über deine bei uns gespeicherten
							Personendaten
						</li>
						<li>
							Recht auf Herausgabe oder Übertragung deiner Personendaten in einem
							gängigen elektronischen Format, soweit du sie uns selbst bekannt
							gegeben hast
						</li>
						<li>
							Recht auf Berichtigung unrichtiger oder unvollständiger Daten
						</li>
						<li>
							Recht auf Löschung deiner Daten, sofern keine gesetzlichen
							Aufbewahrungspflichten oder überwiegenden Interessen entgegenstehen
						</li>
						<li>
							Recht auf Einschränkung bestimmter Bearbeitungen und Recht, einer
							Bearbeitung zu widersprechen
						</li>
						<li>
							Recht auf Beschwerde bei der zuständigen Aufsichtsbehörde:
							Eidgenössischer Datenschutz- und Öffentlichkeitsbeauftragter (EDÖB),
							Feldeggweg 1, 3003 Bern,
							<a href="https://www.edoeb.admin.ch" target="_blank" rel="noopener noreferrer">
								www.edoeb.admin.ch
							</a>
						</li>
					</ul>
					<p>
						Für die Ausübung deiner Rechte wende dich an
						<a href="mailto:al@pfadihue.ch">al@pfadihue.ch</a>. Wir können dafür
						einen Nachweis deiner Identität verlangen.
					</p>
				</section>

				<section>
					<h2>Kontakt und Aktualisierungen</h2>
					<p>
						Fragen zu diesen Hinweisen oder zu deinen Daten kannst du an
						<a href="mailto:al@pfadihue.ch">al@pfadihue.ch</a> richten.
						Wir passen diese Hinweise an, wenn sich DPWeb oder die
						Konfiguration dieser Instanz ändert. Es gilt die jeweils hier
						veröffentlichte Fassung.
					</p>
				</section>
			</template>
		</article>
	</PublicPageLayout>
</template>

<script setup lang="ts">
import { computed, onMounted } from 'vue';
import PublicPageLayout from '../components/PublicPageLayout.vue';

const props = defineProps<{ kind: 'impressum' | 'datenschutz' }>();
const title = computed(() => props.kind === 'impressum' ? 'Impressum' : 'Datenschutzerklärung');

onMounted(() => {
	document.title = `${title.value} – DPWeb`;
});
</script>

<style scoped>
.legal-document {
	max-width: 760px;
	margin: 0 auto;
	padding: 28px 32px;
	background: var(--card-bg);
	border: 1px solid var(--card-border);
	border-radius: 12px;
	box-shadow: 0 1px 6px rgba(0, 0, 0, 0.06);
}

.legal-document h1 {
	margin: 0 0 24px;
	font-size: clamp(1.7rem, 5vw, 2.2rem);
	line-height: 1.2;
}

.legal-document h2 {
	margin: 24px 0 8px;
	font-size: 1.15rem;
	line-height: 1.35;
}

.legal-document p {
	margin: 0 0 12px;
	color: var(--text-secondary);
	overflow-wrap: anywhere;
}

.legal-document a {
	color: var(--accent);
	text-underline-offset: 0.16em;
}

.legal-document a:focus-visible {
	outline: 2px solid var(--accent);
	outline-offset: 3px;
	border-radius: 2px;
}

@media (max-width: 599px) {
	.legal-document {
		padding: 20px 18px;
	}
}
</style>
