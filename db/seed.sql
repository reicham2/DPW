-- ============================================================================
-- Seed-Daten für Entwicklung & Testing
-- Ausführen mit: make db-seed
-- ============================================================================

-- ── Setup überspringen (Debug) ──────────────────────────────────────────────
UPDATE app_settings SET value_text = 'mailto:development@pfadihue.ch' WHERE key = 'push.vapid_subject';
UPDATE app_settings SET value_text = 'debug-tenant' WHERE key = 'azure.tenant_id';
UPDATE app_settings SET value_text = 'debug-client' WHERE key = 'azure.client_id';

-- ── Stufen & Rollen ─────────────────────────────────────────────────────────
INSERT INTO departments (name, color) VALUES
    ('Leiter', '#065f46'),
    ('Pio',    '#6b7280'),
    ('Pfadi',  '#1e40af'),
    ('Wölfe',  '#92400e'),
    ('Biber',  '#7c3aed')
ON CONFLICT (name) DO NOTHING;

UPDATE departments
SET midata_group_id = CASE name
    WHEN 'Biber' THEN '6512'
    WHEN 'Pfadi' THEN '6513'
    WHEN 'Pio' THEN '6534'
    WHEN 'Wölfe' THEN '6529'
    ELSE midata_group_id
END
WHERE name IN ('Biber', 'Pfadi', 'Pio', 'Wölfe');

-- Excel-Import: welche Codes in der Spalte «Wer?» eine Aktivität pro Stufe auslösen.
INSERT INTO activity_import_department_codes (department, code) VALUES
    ('Pfadi', 'P'), ('Pfadi', 'PI'), ('Wölfe', 'W'), ('Biber', 'B')
ON CONFLICT DO NOTHING;

UPDATE roles SET sort_order = 4 WHERE name = 'Mitglied';

INSERT INTO roles (name, color, sort_order) VALUES
    ('Stufenleiter',  '#1e40af', 1),
    ('Leiter',        '#065f46', 2),
    ('Pio',           '#6b7280', 3)
ON CONFLICT (name) DO NOTHING;

INSERT INTO role_permissions (role, can_read_own_dept, can_write_own_dept, can_read_all_depts, can_write_all_depts, activity_read_scope, activity_create_scope, activity_edit_scope, mail_send_scope, mail_templates_scope, event_templates_scope, event_publish_scope, user_dept_scope, user_role_scope, locations_manage_scope, ideenkiste_scope) VALUES
    ('Stufenleiter',  true, true, false, false, 'same_dept', 'own_dept', 'same_dept', 'same_dept', 'own_dept', 'own_dept', 'own_dept', 'own_dept', 'own_dept', 'none', 'own_dept'),
    ('Leiter',        true, true, false, false, 'same_dept', 'own_dept', 'own',       'own',       'none',     'none',     'own',      'none',     'none',     'none', 'own_dept'),
    ('Pio',           true, false, false, false, 'same_dept', 'none',     'none',      'none',      'none',     'none',     'none',     'none',     'none',     'none', 'none')
ON CONFLICT (role) DO NOTHING;

INSERT INTO event_templates (name, department, title, body, is_default)
SELECT 'Standard', d.department, d.title, d.body, TRUE
FROM (VALUES
    ('Allgemein', '{{abteilung}}: {{titel}}', '<p><strong>{{datum}}</strong> | {{startzeit}} – {{endzeit}}</p><p><strong>Ort:</strong> {{ort}}</p><p><strong>Ziel:</strong> {{ziel}}</p><p><strong>Verantwortlich:</strong> {{verantwortlich}}</p><p><strong>TN-Material:</strong> {{tn_material}}</p><p><strong>Schlechtwetter:</strong> {{schlechtwetter}}</p>'),
    ('Leiter',    '{{abteilung}}: {{titel}}', '<p><strong>{{datum}}</strong> | {{startzeit}} – {{endzeit}}</p><p><strong>Ort:</strong> {{ort}}</p><p><strong>Ziel:</strong> {{ziel}}</p><p><strong>Verantwortlich:</strong> {{verantwortlich}}</p><p><strong>TN-Material:</strong> {{tn_material}}</p><p><strong>Schlechtwetter:</strong> {{schlechtwetter}}</p>'),
    ('Pio',       '{{abteilung}}: {{titel}}', '<p><strong>{{datum}}</strong> | {{startzeit}} – {{endzeit}}</p><p><strong>Ort:</strong> {{ort}}</p><p><strong>Ziel:</strong> {{ziel}}</p><p><strong>Verantwortlich:</strong> {{verantwortlich}}</p><p><strong>TN-Material:</strong> {{tn_material}}</p><p><strong>Schlechtwetter:</strong> {{schlechtwetter}}</p>'),
    ('Pfadi',     '{{abteilung}}: {{titel}}', '<p><strong>{{datum}}</strong> | {{startzeit}} – {{endzeit}}</p><p><strong>Ort:</strong> {{ort}}</p><p><strong>Ziel:</strong> {{ziel}}</p><p><strong>Verantwortlich:</strong> {{verantwortlich}}</p><p><strong>TN-Material:</strong> {{tn_material}}</p><p><strong>Schlechtwetter:</strong> {{schlechtwetter}}</p>'),
    ('Wölfe',     '{{abteilung}}: {{titel}}', '<p><strong>{{datum}}</strong> | {{startzeit}} – {{endzeit}}</p><p><strong>Ort:</strong> {{ort}}</p><p><strong>Ziel:</strong> {{ziel}}</p><p><strong>Verantwortlich:</strong> {{verantwortlich}}</p><p><strong>TN-Material:</strong> {{tn_material}}</p><p><strong>Schlechtwetter:</strong> {{schlechtwetter}}</p>'),
    ('Biber',     '{{abteilung}}: {{titel}}', '<p><strong>{{datum}}</strong> | {{startzeit}} – {{endzeit}}</p><p><strong>Ort:</strong> {{ort}}</p><p><strong>Ziel:</strong> {{ziel}}</p><p><strong>Verantwortlich:</strong> {{verantwortlich}}</p><p><strong>TN-Material:</strong> {{tn_material}}</p><p><strong>Schlechtwetter:</strong> {{schlechtwetter}}</p>')
) AS d(department, title, body)
WHERE NOT EXISTS (
    SELECT 1 FROM event_templates t WHERE t.department = d.department
);

INSERT INTO mail_templates (name, department, subject, body, recipients, cc, is_default)
SELECT 'Standard', d.department, '', '', '{}', '{}', TRUE
FROM (VALUES ('Leiter'), ('Pio'), ('Pfadi'), ('Wölfe'), ('Biber')) AS d(department)
WHERE NOT EXISTS (
    SELECT 1 FROM mail_templates t
    WHERE t.department = d.department AND t.is_default = TRUE
);

-- ── Test-Benutzer ───────────────────────────────────────────────────────────
INSERT INTO users (id, microsoft_oid, email, display_name, department, role, avatar_color) VALUES
    ('a0000000-0000-0000-0000-000000000001', 'oid-admin',        'development@pfadihue.ch',     'Admin User',       'Leiter', 'admin',         '#e84393'),
    ('a0000000-0000-0000-0000-000000000002', 'oid-stufenleiter', 'stufenleiter@pfadihue.ch', 'Stufen Leiter', 'Pfadi',  'Stufenleiter',  '#6c5ce7'),
    ('a0000000-0000-0000-0000-000000000003', 'oid-leiter1',      'leiter1@pfadihue.ch',   'Leiter Eins',      'Pfadi',  'Leiter',        '#0984e3'),
    ('a0000000-0000-0000-0000-000000000004', 'oid-leiter2',      'leiter2@pfadihue.ch',   'Leiter Zwei',      'Wölfe',  'Leiter',        '#00b894'),
    ('a0000000-0000-0000-0000-000000000005', 'oid-pio1',         'pio1@pfadihue.ch',      'Pio Eins',         'Pio',    'Pio',           '#fdcb6e'),
    ('a0000000-0000-0000-0000-000000000006', 'oid-leiter3',      'leiter3@pfadihue.ch',   'Leiter Drei',      'Biber',  'Leiter',        '#e17055')
ON CONFLICT (microsoft_oid) DO NOTHING;

-- ── Test-Aktivitäten ────────────────────────────────────────────────────────
INSERT INTO activities (id, title, date, start_time, end_time, goal, location, responsible, department, material, tn_material, siko_text, bad_weather_info) VALUES

    -- Pfadi-Aktivität (vergangen)
    ('b0000000-0000-0000-0000-000000000001',
     'Geländespiel im Wald',
     CURRENT_DATE - INTERVAL '7 days',
     '14:00', '17:00',
     'Orientierung und Teamwork üben',
     'Waldlichtung Hüttenberg',
     ARRAY['a0000000-0000-0000-0000-000000000003', 'a0000000-0000-0000-0000-000000000002'],
     'Pfadi',
     '[{"name": "Karte 1:25000", "responsible": ["a0000000-0000-0000-0000-000000000003"]}, {"name": "Kompass (5x)", "responsible": []}, {"name": "Posten-Blätter", "responsible": ["a0000000-0000-0000-0000-000000000002"]}]'::jsonb,
    '["Wasserflaschen", "Notfallkarte"]'::jsonb,
     NULL,
     'Aktivität findet im Pfadiheim statt mit Indoor-Posten'),

    -- Pfadi-Aktivität (heute)
    ('b0000000-0000-0000-0000-000000000002',
     'Pioniertechnik: Seilbrücke',
     CURRENT_DATE,
     '13:30', '17:00',
     'Seilbrücke bauen und Knoten repetieren',
     'Pfadiheim Hüetli',
     ARRAY['a0000000-0000-0000-0000-000000000003'],
     'Pfadi',
     '[{"name": "Seil 20m (3x)", "responsible": ["a0000000-0000-0000-0000-000000000003"]}, {"name": "Blachen (4x)", "responsible": []}, {"name": "Zeltmaterial", "responsible": ["a0000000-0000-0000-0000-000000000002"]}]'::jsonb,
    '["Rucksack", "Wanderschuhe"]'::jsonb,
     'Nächstes Spital: Kantonsspital, 10 Min. Kontakt: 044 123 45 67. Notfallnummern bei Leitung.',
     NULL),

    -- Wölfe-Aktivität (nächste Woche)
    ('b0000000-0000-0000-0000-000000000003',
     'Schatzsuche',
     CURRENT_DATE + INTERVAL '5 days',
     '14:00', '16:30',
     'Spielerisch die Umgebung erkunden',
     'Schulhaus Dorf',
     ARRAY['a0000000-0000-0000-0000-000000000004'],
     'Wölfe',
     '[{"name": "Schatzkiste", "responsible": ["a0000000-0000-0000-0000-000000000004"]}, {"name": "Hinweis-Zettel (20x)", "responsible": []}]'::jsonb,
    '["Outdoor-Kleidung"]'::jsonb,
     NULL,
     'Schatzsuche wird im Schulhaus durchgeführt'),

    -- Pio-Aktivität (nächste Woche)
    ('b0000000-0000-0000-0000-000000000004',
     'Biwak-Vorbereitung',
     CURRENT_DATE + INTERVAL '10 days',
     '10:00', '16:00',
     'Material für Biwak zusammenstellen und Menüplanung',
     'Pfadiheim Hüetli',
     ARRAY['a0000000-0000-0000-0000-000000000005'],
     'Pio',
     '[{"name": "Kocher (2x)", "responsible": ["a0000000-0000-0000-0000-000000000005"]}, {"name": "Pfannen-Set", "responsible": []}, {"name": "Lebensmittel-Liste", "responsible": ["a0000000-0000-0000-0000-000000000005"]}]'::jsonb,
    '["Teller", "Besteck", "Schlafsack"]'::jsonb,
     NULL,
     NULL),

    -- Biber-Aktivität (in 2 Wochen)
    ('b0000000-0000-0000-0000-000000000005',
     'Bastelnachmittag',
     CURRENT_DATE + INTERVAL '14 days',
     '14:00', '16:00',
     'Kreativität fördern und Spass haben',
     'Gemeindesaal',
     ARRAY['a0000000-0000-0000-0000-000000000006'],
     'Biber',
     '[{"name": "Bastelpapier", "responsible": []}, {"name": "Schere (10x)", "responsible": ["a0000000-0000-0000-0000-000000000006"]}, {"name": "Leim", "responsible": []}]'::jsonb,
    '["Malschürze", "Wasserflasche"]'::jsonb,
     NULL,
     NULL),

    -- Leiter-Aktivität (ohne Material)
    ('b0000000-0000-0000-0000-000000000006',
     'Leiterbesprechung Q3',
     CURRENT_DATE + INTERVAL '3 days',
     '19:00', '21:00',
     'Quartalsplanung und Rückblick',
     'Pfadiheim Hüetli',
     ARRAY['a0000000-0000-0000-0000-000000000001', 'a0000000-0000-0000-0000-000000000002'],
     'Leiter',
     '[]'::jsonb,
    '[]'::jsonb,
     NULL,
     NULL),

    -- Pfadi: Wanderung (in 4 Tagen)
    ('b0000000-0000-0000-0000-000000000007',
     'Wanderung Säntis',
     CURRENT_DATE + INTERVAL '4 days',
     '08:00', '16:00',
     'Alpine Tour und Naturkunde',
     'Appenzell, Säntis',
     ARRAY['a0000000-0000-0000-0000-000000000002'],
     'Pfadi',
     '[{"name": "Topomaps", "responsible": ["a0000000-0000-0000-0000-000000000002"]}, {"name": "Erste-Hilfe-Rucksack", "responsible": []}, {"name": "Proviant für 8h", "responsible": ["a0000000-0000-0000-0000-000000000003"]}]'::jsonb,
    '["Wanderschuhe", "Regenjacke", "Trinkflasche"]'::jsonb,
     'Sanitäter: Stufen Leiter (Handy stets erreichbar). Notfall Alpine Rettung: 1414',
     'Alternativ: Schloss Appenzell besichtiging'),

    -- Wölfe: Kochkurs (in 6 Tagen)
    ('b0000000-0000-0000-0000-000000000008',
     'Pizza selber backen',
     CURRENT_DATE + INTERVAL '6 days',
     '15:00', '18:30',
     'Teig kneten und Pizza belegen',
     'Schulhaus Dorf',
     ARRAY['a0000000-0000-0000-0000-000000000004'],
     'Wölfe',
     '[{"name": "Mehl (5kg)", "responsible": ["a0000000-0000-0000-0000-000000000004"]}, {"name": "Belag (Käse, Tomaten, Salami)", "responsible": ["a0000000-0000-0000-0000-000000000004"]}, {"name": "Pizzaschaufel (3x)", "responsible": []}]'::jsonb,
    '["Schürze", "Dose für Resten"]'::jsonb,
     NULL,
     'Backofen im Schulhaus Küche'),

    -- Biber: Badetag (in 8 Tagen)
    ('b0000000-0000-0000-0000-000000000009',
     'Badetag im Freibad',
     CURRENT_DATE + INTERVAL '8 days',
     '14:00', '16:30',
     'Schwimmen und Plantschen lernen',
     'Freibad Grünwald',
     ARRAY['a0000000-0000-0000-0000-000000000006'],
     'Biber',
     '[{"name": "Schwimmleuchten (10x)", "responsible": []}, {"name": "Schwimmflügel-Set", "responsible": ["a0000000-0000-0000-0000-000000000006"]}, {"name": "Mikrofon Badeverbot-Info", "responsible": []}]'::jsonb,
    '["Badekleidung", "Badetuch"]'::jsonb,
     'Bademeister vor Ort, Erste Hilfe durch Leiter Drei',
     'Nur bei Schönwetter'),

    -- Pio: Felsklettern (in 9 Tagen)
    ('b0000000-0000-0000-0000-000000000010',
     'Felsklettern: Seile und Sicherung',
     CURRENT_DATE + INTERVAL '9 days',
     '09:00', '17:00',
     'Klettertechniken und Sicherheit trainieren',
     'Alpstein',
     ARRAY['a0000000-0000-0000-0000-000000000005'],
     'Pio',
     '[{"name": "Klettergurt (4x)", "responsible": ["a0000000-0000-0000-0000-000000000005"]}, {"name": "Kletterseile 50m", "responsible": ["a0000000-0000-0000-0000-000000000005"]}, {"name": "Karabiner-Set", "responsible": []}, {"name": "Sturzpuffer", "responsible": []}]'::jsonb,
    '["Kletterhelm", "feste Schuhe", "Handschuhe"]'::jsonb,
     'Seilschaft max 2 Personen. Notfall: Bergwacht 140. Leiter Pio Eins begleitet.',
     'Nur bei stabiler Wetterlage'),

    -- Pfadi: Übernachtung im Tipi (in 11 Tagen)
    ('b0000000-0000-0000-0000-000000000011',
     'Tipi-Nacht',
     CURRENT_DATE + INTERVAL '11 days',
     '17:00', '09:00',
     'Draußen übernachten und Lagerfeuer genießen',
     'Naturlehrgebiet Eggenberg',
     ARRAY['a0000000-0000-0000-0000-000000000003', 'a0000000-0000-0000-0000-000000000002'],
     'Pfadi',
     '[{"name": "Tipis (2x)", "responsible": ["a0000000-0000-0000-0000-000000000003"]}, {"name": "Schlafsäcke (8x)", "responsible": []}, {"name": "Isomatten (10x)", "responsible": ["a0000000-0000-0000-0000-000000000002"]}, {"name": "Brennholz", "responsible": []}, {"name": "Grill & Töpfe", "responsible": ["a0000000-0000-0000-0000-000000000003"]}]'::jsonb,
    '["Schlafsack", "Taschenlampe", "warme Kleidung"]'::jsonb,
     'Nachtbereitschaft: Leiter Eins hat GPS-Tracker. Notfallnummer vor Ort ausgehängt.',
     'Bei Gewitter: Übernachtung im Pfadiheim alternate'),

    -- Wölfe & Pfadi gemeinsam: Waldspiele (in 12 Tagen, LOCATION OVERLAP TEST 1)
    ('b0000000-0000-0000-0000-000000000012',
     'Waldspiele kombiniert (Pfadi & Wölfe)',
     CURRENT_DATE + INTERVAL '12 days',
     '10:00', '12:30',
     'Gemeinsame Waldspiele und Verbandsgeist',
     'Waldlichtung Hüttenberg',
     ARRAY['a0000000-0000-0000-0000-000000000002', 'a0000000-0000-0000-0000-000000000004'],
     'Pfadi',
     '[{"name": "Fahnen (4x)", "responsible": ["a0000000-0000-0000-0000-000000000002"]}, {"name": "Pfeifen (3x)", "responsible": ["a0000000-0000-0000-0000-000000000004"]}, {"name": "Urkunden", "responsible": []}]'::jsonb,
    '["Trinkflasche", "Wetterfeste Kleidung"]'::jsonb,
     NULL,
     NULL),

    -- Wölfe: Nachmittagstraining (in 12 Tagen, LOCATION OVERLAP TEST 2 - gleiche Zeit + Ort, andere Abteilung)
    ('b0000000-0000-0000-0000-000000000013',
     'Wölfe-Nachmittagstraining',
     CURRENT_DATE + INTERVAL '12 days',
     '10:00', '12:30',
     'Gerätetraining auf dem Sportplatz',
     'Waldlichtung Hüttenberg',
     ARRAY['a0000000-0000-0000-0000-000000000004'],
     'Wölfe',
     '[{"name": "Springseile (5x)", "responsible": []}, {"name": "Hütchen (20x)", "responsible": ["a0000000-0000-0000-0000-000000000004"]}, {"name": "Fußbälle (3x)", "responsible": []}]'::jsonb,
    '["Turnschuhe", "Trinkflasche"]'::jsonb,
     NULL,
    'Zeitgleich mit Pfadi-Waldspiel – koordinierte Aktivitäten'),

    -- Vergangene Aktivität ohne Wetter-Snapshot (Freeze-Fehlerfall testbar)
    ('b0000000-0000-0000-0000-000000000014',
    'Rückblickabend Biber',
    CURRENT_DATE - INTERVAL '20 days',
    '18:30', '20:00',
    'Abzeichen reflektieren und Fotos schauen',
    'Pfadiheim Hüetli',
    ARRAY['a0000000-0000-0000-0000-000000000006'],
    'Biber',
    '[]'::jsonb,
    '["Znüni", "Hausschuhe"]'::jsonb,
    NULL,
    'Bei Bedarf wird auf Bastelraum ausgewichen');

-- ── Programm-Einträge ───────────────────────────────────────────────────────

-- Programme für "Geländespiel im Wald" (14:00–17:00)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000001',  15, 'Einstieg',          'Begrüssung und Erklärung der Regeln',         ARRAY['a0000000-0000-0000-0000-000000000003']),
    ('b0000000-0000-0000-0000-000000000001', 105, 'Geländespiel',      'Posten im Wald ablaufen mit Karte & Kompass',  ARRAY['a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000001',  30, 'Auswertung',        'Punkte zählen und Sieger küren',               ARRAY['a0000000-0000-0000-0000-000000000003']),
    ('b0000000-0000-0000-0000-000000000001',  30, 'Abschluss',         'Zvieri und Aufräumen',                         ARRAY['a0000000-0000-0000-0000-000000000002']);

-- Programme für "Pioniertechnik: Seilbrücke" (13:30–17:00)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000002',  45, 'Knoten-Repetition', 'Mastwurf, Kreuzknoten, Achterknoten üben',     ARRAY['a0000000-0000-0000-0000-000000000003']),
    ('b0000000-0000-0000-0000-000000000002',  30, 'Brücke planen',     'Standort wählen und Skizze zeichnen',          ARRAY['a0000000-0000-0000-0000-000000000003']),
    ('b0000000-0000-0000-0000-000000000002', 105, 'Brücke bauen',      'Seilbrücke aufbauen in Gruppen',               ARRAY['a0000000-0000-0000-0000-000000000003']),
    ('b0000000-0000-0000-0000-000000000002',  30, 'Überquerung & Abbau', 'Jede Gruppe überquert, danach Abbau',        ARRAY['a0000000-0000-0000-0000-000000000003']);

-- Programme für "Schatzsuche" (14:00–16:30)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000003',  20, 'Einführung',        'Geschichte erzählen und Gruppen bilden',        ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000003',  85, 'Schatzsuche',       'Hinweise suchen und Rätsel lösen',             ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000003',  15, 'Schatz öffnen',     'Gemeinsam den Schatz öffnen',                  ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000003',  30, 'Zvieri',            'Zvieri und Verabschiedung',                    ARRAY['a0000000-0000-0000-0000-000000000004']);

-- Programme für "Wanderung Säntis" (08:00–16:00)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000007',  60, 'Treffpunkt & Start', 'Ausrüstungskontrolle und Kurzbriefing',        ARRAY['a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000007', 180, 'Start Wanderung',   'Asphalt bis Berghütte',                        ARRAY['a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000007', 120, 'Gipfel & Picknick',  'Mittagspause mit Aussicht',                    ARRAY['a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000007', 120, 'Abstieg',           'Zurück zum Startpunkt',                        ARRAY['a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000007',   0, 'Debrief & Ende',    'Erlebnisse teilen, Abfahrt',                   ARRAY['a0000000-0000-0000-0000-000000000002']);

-- Programme für "Pizza selber backen" (15:00–18:30)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000008',  15, 'Einstieg',          'Pizzageschichte und Teig-Zutaten erklären',    ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000008',  45, 'Teig kneten',       'Jedes Kind knetet seinen Teig',                ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000008',  30, 'Formen & Belegen',  'Pizza-Formen verzieren und belegen',           ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000008',  90, 'Backen & Essen',    'Im Ofen backen und gemeinsam essen',           ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000008',  30, 'Aufräumen & Tschüss', 'Küche putzen und bis bald',                   ARRAY['a0000000-0000-0000-0000-000000000004']);

-- Programme für "Badetag im Freibad" (14:00–16:30)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000009',  15, 'Umzug & Belegung',  'Umzug ins Freibad, Platz suchen',              ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000009',  30, 'Sicherheitsbriefing', 'Regeln erklären und Wassergewöhnung',        ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000009',  60, 'Freischwimmen',    'Freies Spielen im Wasser und Becken',         ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000009',  30, 'Flaschenbad',       'Erfrischungen und Snack am Beckenrand',        ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000009',  15, 'Umzug & Ende',      'Zurück zur Sammelstelle',                      ARRAY['a0000000-0000-0000-0000-000000000006']);

-- Programme für "Felsklettern: Seile und Sicherung" (09:00–17:00)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000010',  60, 'Anmarsch & Setup',  'Zu Kletterplatz gehen, Ausrüstung aufbauen',   ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000010',  60, 'Theorie Knoten',    'Kletterknoten und Sicherung üben',             ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000010',  90, 'Erste Kletter',     'Beginners an easy Via mit Sicherung',          ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000010',  60, 'Mittagspause',      'Proviant und Aussicht genießen',               ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000010', 150, 'Fortgeschrittene',  'Schwierigere Routen für Erfahrene',            ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000010',  60, 'Abbau & Rückweg',   'Material packen und Debrief',                  ARRAY['a0000000-0000-0000-0000-000000000005']);

-- Programme für "Tipi-Nacht" (17:00–09:00 Folgetag)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000011',  60, 'Anreise & Aufbau', 'Tipis aufbauen und Schlafplätze herrichten',  ARRAY['a0000000-0000-0000-0000-000000000003', 'a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000011',  60, 'Feuer & Essen',    'Lagerfeuer entzünden und Abendessen kochen',   ARRAY['a0000000-0000-0000-0000-000000000003']),
    ('b0000000-0000-0000-0000-000000000011', 120, 'Lagerfeuer-Programm', 'Geschichten, Lieder, Spiele ums Feuer',     ARRAY['a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000011', 720, 'Zubettmachen',     'Runterfahren und Schlafen gehen',              ARRAY['a0000000-0000-0000-0000-000000000003', 'a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000011',   0, 'Frühstück & Abbau', 'Frühstück zubereiten und Tipis abbauen',      ARRAY['a0000000-0000-0000-0000-000000000002']);

-- Programme für "Waldspiele kombiniert (Pfadi & Wölfe)" (10:00–12:30)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000012',  15, 'Begrüssung',       'Verbands- und Gruppengeist aktivieren',        ARRAY['a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000012',  75, 'Gemischte Spiele', 'Alters-Mix: Staffeln und Teamspiele',          ARRAY['a0000000-0000-0000-0000-000000000002', 'a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000012',  30, 'Prämierung',       'Sieger küren und Urkunden verteilen',          ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000012',  30, 'Zvieri & Ende',    'Gemeinsamer Zvieri',                           ARRAY['a0000000-0000-0000-0000-000000000002']);

-- Programme für "Wölfe-Nachmittagstraining" (10:00–12:30)
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000013',  15, 'Aufwärmspiel',     'Fangis und Ballgewöhnung',                     ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000013',  45, 'Koordinations-Parcours', 'Hütchen-Slalom und Sprünge',             ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000013',  45, 'Freispiel & Tore', 'Mannschaftsspiele auf Kleinfeldern',           ARRAY['a0000000-0000-0000-0000-000000000004']),
    ('b0000000-0000-0000-0000-000000000013',  45, 'Cool-down',        'Dehnübungen und Abklatschen',                  ARRAY['a0000000-0000-0000-0000-000000000004']);

-- Lange Programmbeschreibungen für realistische UI-Tests (Zeilenumbruch/Lesbarkeit)
UPDATE programs
SET description = TRIM(
    COALESCE(description, '') || E'\n\n'
    || 'Ablauf im Detail: Die Leitung startet diesen Block jeweils mit einer kurzen Zielklärung und überprüft danach Material, Rollen und Sicherheitsregeln sichtbar mit der ganzen Gruppe. '
    || 'Während der Durchführung werden Zwischenstände dokumentiert, spontane Anpassungen transparent kommuniziert und feste Übergänge mit Trinkpause eingeplant, damit das Szenario für die Programmanzeige realistisch lang und inhaltlich dicht bleibt.'
)
WHERE activity_id IN (
    'b0000000-0000-0000-0000-000000000001',
    'b0000000-0000-0000-0000-000000000002',
    'b0000000-0000-0000-0000-000000000003',
    'b0000000-0000-0000-0000-000000000007',
    'b0000000-0000-0000-0000-000000000008',
    'b0000000-0000-0000-0000-000000000009',
    'b0000000-0000-0000-0000-000000000010',
    'b0000000-0000-0000-0000-000000000011',
    'b0000000-0000-0000-0000-000000000012',
    'b0000000-0000-0000-0000-000000000013'
);

-- Fehlende Programmpunkte ergänzen, damit alle Seed-Aktivitäten realistische Timelines haben
INSERT INTO programs (activity_id, duration_minutes, title, description, responsible) VALUES
    ('b0000000-0000-0000-0000-000000000004',  45, 'Kickoff & Zielbild',
     'Zum Start werden Materialstand, Tagesziele und Verantwortlichkeiten gemeinsam abgestimmt. Danach legt die Gruppe fest, welche Teile für Logistik, Menüplanung und Sicherheit priorisiert werden, damit spätere Entscheidungen nachvollziehbar bleiben.',
     ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000004', 150, 'Materialstationen & Packlisten',
     'In rotierenden Kleingruppen wird das Biwakmaterial an mehreren Stationen geprüft, fehlende Gegenstände werden dokumentiert und direkt mit einer Ersatzstrategie ergänzt. Parallel entsteht eine belastbare Packliste, die sowohl Gewicht, Transport als auch Wetteroptionen abdeckt.',
     ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000004', 105, 'Menüplanung & Kochablauf',
     'Das Team erstellt einen vollständigen Ablauf von Einkauf bis Ausgabe, inklusive Allergiehinweisen, Portionsberechnung und Notfallreserve. Abschließend werden Rollen für Vorbereitung, Hygiene-Checks und Abwasch verteilt, damit der Einsatz unter realen Bedingungen testbar ist.',
     ARRAY['a0000000-0000-0000-0000-000000000005']),
    ('b0000000-0000-0000-0000-000000000004',  60, 'Review & Abschlussrunde',
     'In der Schlussrunde werden offene Punkte gesammelt, Risiken priorisiert und Verantwortliche mit konkreten Deadlines festgelegt. Das Ergebnis ist ein belastbarer Plan mit klaren Übergaben für die nächste Vorbereitungseinheit.',
     ARRAY['a0000000-0000-0000-0000-000000000005']),

    ('b0000000-0000-0000-0000-000000000005',  30, 'Ankommen & Materialbriefing',
     'Zu Beginn richtet die Leitung die Bastelzonen ein und erklärt den Kindern den Ablauf in einfachen Schritten. Dabei werden Werkzeuge und Sicherheitsregeln gemeinsam wiederholt, damit auch jüngere Teilnehmende sicher mitarbeiten können.',
     ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000005',  75, 'Bastelwerkstatt in Gruppen',
     'Die Kinder arbeiten in kleinen Teams an mehreren Projekten, wechseln nach Zeitfenster die Stationen und dokumentieren ihre Ideen mit kurzen Präsentationen. Die Leitung begleitet aktiv, unterstützt feinmotorische Schritte und hält den Materialverbrauch für die Nachbereitung fest.',
     ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000005',  15, 'Präsentation & Aufräumen',
     'Zum Ende werden die fertigen Werke vorgestellt, positives Feedback gesammelt und gemeinsame Aufräumaufgaben verteilt. So wird der Nachmittag sauber abgeschlossen und gleichzeitig ein ruhiger Übergang für Elternabholung geschaffen.',
     ARRAY['a0000000-0000-0000-0000-000000000006']),

    ('b0000000-0000-0000-0000-000000000006',  25, 'Begrüssung & Agenda-Check',
     'Die Leitungsrunde priorisiert Traktanden, klärt Entscheidungswege und hält offene Punkte aus der letzten Sitzung fest. Bereits hier werden Zuständigkeiten sichtbar verteilt, damit der weitere Verlauf fokussiert bleibt.',
     ARRAY['a0000000-0000-0000-0000-000000000001', 'a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000006',  70, 'Quartalsplanung mit Szenarien',
     'Für jedes Team werden Ressourcen, Terminüberschneidungen und Alternativszenarien strukturiert durchgearbeitet. Entscheidungen werden direkt protokolliert und mit Verantwortlichen, Fristen und Kommunikationskanal hinterlegt.',
     ARRAY['a0000000-0000-0000-0000-000000000001', 'a0000000-0000-0000-0000-000000000002']),
    ('b0000000-0000-0000-0000-000000000006',  25, 'Rückblick & Beschlussliste',
     'Zum Abschluss werden Risiken, Learnings und nächste Schritte zusammengeführt und als verbindliche Beschlussliste verabschiedet. Dadurch ist sichergestellt, dass Folgeaufgaben ohne Interpretationsspielraum in die Teams zurückgehen.',
     ARRAY['a0000000-0000-0000-0000-000000000001', 'a0000000-0000-0000-0000-000000000002']),

    ('b0000000-0000-0000-0000-000000000014',  20, 'Ankommen & Bilderwand',
     'Nach der Begrüssung richten die Kinder gemeinsam eine Bilderwand ein und wählen Schlüsselmomente aus der letzten Phase. Die Leitung moderiert den Einstieg so, dass jedes Kind mit einer kurzen Erinnerung aktiv teilnehmen kann.',
     ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000014',  45, 'Reflexion in Kleingruppen',
     'In moderierten Gruppen werden Erlebnisse, Herausforderungen und persönliche Fortschritte besprochen, während eine Person die Kernaussagen notiert. Die Ergebnisse werden anschließend im Plenum zusammengeführt und für den nächsten Zyklus priorisiert.',
     ARRAY['a0000000-0000-0000-0000-000000000006']),
    ('b0000000-0000-0000-0000-000000000014',  25, 'Abzeichen-Review & Ausblick',
     'Zum Ende werden Abzeichenstände erklärt, offene Schritte transparent gemacht und konkrete nächste Ziele pro Kind definiert. Damit entsteht ein realistischer Abschlussblock mit klarer Kommunikation gegenüber Kindern und Eltern.',
     ARRAY['a0000000-0000-0000-0000-000000000006']);

-- Mail-Templates mit Beispielinhalt
UPDATE mail_templates SET
    subject = 'Einladung zur Pfadi-Aktivität: {{titel}}',
    body = '<p>Liebe Eltern</p><p>Wir laden herzlich zur nächsten Aktivität ein:</p><p>📅 Datum: {{datum}}<br>🕐 Zeit: {{startzeit}} – {{endzeit}}<br>📍 Ort: {{ort}}</p><p>Ziel: {{ziel}}</p><p>Bei Schlechtwetter: {{schlechtwetter}}</p><p>Freundliche Grüsse<br>{{absender_name}}<br>{{absender_email}}</p>',
    recipients = ARRAY['eltern-pfadi@pfadihue.ch']
WHERE department = 'Pfadi' AND is_default = TRUE;

UPDATE mail_templates SET
    subject = 'Wölfe-Aktivität: {{titel}}',
    body = '<p>Liebe Eltern</p><p>Die nächste Wölfe-Aktivität steht an:</p><p>📅 {{datum_kurz}}<br>🕐 {{startzeit}} – {{endzeit}}<br>📍 {{ort}}</p><p>Mitbringen: wetterfeste Kleidung, Zvieri</p><p>Bis bald!<br>Das Wölfe-Team<br>{{absender_name}}</p>',
    recipients = ARRAY['eltern-woelfe@pfadihue.ch']
WHERE department = 'Wölfe' AND is_default = TRUE;

-- ── Formular-Vorlagen ───────────────────────────────────────────────────────

-- Pfadi: Standard-Anmeldung (is_default = true)
INSERT INTO form_templates (id, name, department, form_type, is_default, template_config, created_by) VALUES
    ('c0000000-0000-0000-0000-000000000001',
     'Standard-Anmeldung Pfadi',
     'Pfadi',
     'registration',
     true,
     '[
        {"question_text": "Angaben zum Kind", "question_type": "section", "position": 0, "is_required": false, "metadata": {"subtitle": "Bitte vollständig ausfüllen"}},
        {"question_text": "Vorname & Name", "question_type": "text_input", "position": 1, "is_required": true, "metadata": {}},
        {"question_text": "Pfadiname", "question_type": "text_input", "position": 2, "is_required": false, "metadata": {}},
        {"question_text": "T-Shirt Grösse", "question_type": "dropdown", "position": 3, "is_required": true, "metadata": {"choices": [{"id": "xs", "label": "XS"}, {"id": "s", "label": "S"}, {"id": "m", "label": "M"}, {"id": "l", "label": "L"}, {"id": "xl", "label": "XL"}]}},
        {"question_text": "Kontakt", "question_type": "section", "position": 4, "is_required": false, "metadata": {"subtitle": "Erreichbare Person während der Aktivität"}},
        {"question_text": "Telefon Eltern", "question_type": "text_input", "position": 5, "is_required": true, "metadata": {}},
        {"question_text": "E-Mail", "question_type": "text_input", "position": 6, "is_required": true, "metadata": {}},
        {"question_text": "Verpflegung", "question_type": "single_choice", "position": 7, "is_required": true, "metadata": {"choices": [{"id": "normal", "label": "Normal"}, {"id": "vegetarisch", "label": "Vegetarisch"}, {"id": "vegan", "label": "Vegan"}, {"id": "laktosefrei", "label": "Laktosefrei"}]}},
        {"question_text": "Allergien / Unverträglichkeiten", "question_type": "text_input", "position": 8, "is_required": false, "metadata": {"multiline": true}},
        {"question_text": "Welche Aktivitäten bevorzugt dein Kind?", "question_type": "multiple_choice", "position": 9, "is_required": false, "metadata": {"choices": [{"id": "wandern", "label": "Wandern"}, {"id": "pioniertechnik", "label": "Pioniertechnik"}, {"id": "kochen", "label": "Kochen"}, {"id": "spiele", "label": "Spiele"}, {"id": "basteln", "label": "Basteln"}]}},
        {"question_text": "Bemerkungen", "question_type": "text_input", "position": 10, "is_required": false, "metadata": {"multiline": true}}
     ]'::jsonb,
     'a0000000-0000-0000-0000-000000000001')
ON CONFLICT (department, form_type, name) DO NOTHING;

-- Pfadi: Abmeldung
INSERT INTO form_templates (id, name, department, form_type, is_default, template_config, created_by) VALUES
    ('c0000000-0000-0000-0000-000000000002',
     'Standard-Abmeldung Pfadi',
     'Pfadi',
     'deregistration',
     false,
     '[
        {"question_text": "Abmeldung", "question_type": "section", "position": 0, "is_required": false, "metadata": {"subtitle": "Bitte den Grund angeben"}},
        {"question_text": "Vorname & Name", "question_type": "text_input", "position": 1, "is_required": true, "metadata": {}},
        {"question_text": "Grund der Abmeldung", "question_type": "dropdown", "position": 2, "is_required": true, "metadata": {"choices": [{"id": "krank", "label": "Krankheit"}, {"id": "ferien", "label": "Ferien"}, {"id": "andere", "label": "Andere Verpflichtung"}, {"id": "sonstiges", "label": "Sonstiges"}]}},
        {"question_text": "Details", "question_type": "text_input", "position": 3, "is_required": false, "metadata": {"multiline": true}}
     ]'::jsonb,
     'a0000000-0000-0000-0000-000000000001')
ON CONFLICT (department, form_type, name) DO NOTHING;

-- Wölfe: Standard-Anmeldung (is_default = true)
INSERT INTO form_templates (id, name, department, form_type, is_default, template_config, created_by) VALUES
    ('c0000000-0000-0000-0000-000000000003',
     'Standard-Anmeldung Wölfe',
     'Wölfe',
     'registration',
     true,
     '[
        {"question_text": "Angaben zum Wolf", "question_type": "section", "position": 0, "is_required": false, "metadata": {"subtitle": ""}},
        {"question_text": "Vorname & Name", "question_type": "text_input", "position": 1, "is_required": true, "metadata": {}},
        {"question_text": "Geburtsdatum", "question_type": "text_input", "position": 2, "is_required": true, "metadata": {}},
        {"question_text": "Liebste Farbe", "question_type": "dropdown", "position": 3, "is_required": false, "metadata": {"choices": [{"id": "rot", "label": "Rot"}, {"id": "blau", "label": "Blau"}, {"id": "gruen", "label": "Grün"}, {"id": "gelb", "label": "Gelb"}]}},
        {"question_text": "Kontakt Eltern", "question_type": "section", "position": 4, "is_required": false, "metadata": {}},
        {"question_text": "Telefon", "question_type": "text_input", "position": 5, "is_required": true, "metadata": {}},
        {"question_text": "Essgewohnheiten", "question_type": "single_choice", "position": 6, "is_required": true, "metadata": {"choices": [{"id": "alles", "label": "Isst alles"}, {"id": "vegetarisch", "label": "Vegetarisch"}, {"id": "other", "label": "Anderes (bitte angeben)"}]}},
        {"question_text": "Besonderes", "question_type": "text_input", "position": 7, "is_required": false, "metadata": {"multiline": true}}
     ]'::jsonb,
     'a0000000-0000-0000-0000-000000000001')
ON CONFLICT (department, form_type, name) DO NOTHING;

-- Pio: Standard-Anmeldung (is_default = true)
INSERT INTO form_templates (id, name, department, form_type, is_default, template_config, created_by) VALUES
    ('c0000000-0000-0000-0000-000000000004',
     'Standard-Anmeldung Pio',
     'Pio',
     'registration',
     true,
     '[
        {"question_text": "Persönliche Angaben", "question_type": "section", "position": 0, "is_required": false, "metadata": {"subtitle": "Für den Biwak"}},
        {"question_text": "Vorname & Name", "question_type": "text_input", "position": 1, "is_required": true, "metadata": {}},
        {"question_text": "Alter", "question_type": "text_input", "position": 2, "is_required": true, "metadata": {}},
        {"question_text": "Erfahrung Outdoor", "question_type": "dropdown", "position": 3, "is_required": true, "metadata": {"choices": [{"id": "keine", "label": "Keine"}, {"id": "wenig", "label": "Wenig"}, {"id": "mittel", "label": "Mittel"}, {"id": "viel", "label": "Viel"}]}},
        {"question_text": "Transportmittel zum Treffpunkt", "question_type": "single_choice", "position": 4, "is_required": true, "metadata": {"choices": [{"id": "selbst", "label": "Komme selbst"}, {"id": "eltern", "label": "Werde gebracht"}, {"id": "oev", "label": "ÖV"}]}},
        {"question_text": "Was möchtest du lernen?", "question_type": "multiple_choice", "position": 5, "is_required": false, "metadata": {"choices": [{"id": "feuer", "label": "Feuermachen"}, {"id": "orientierung", "label": "Orientierung"}, {"id": "seiltech", "label": "Seiltechnik"}, {"id": "kochen", "label": "Outdoor-Kochen"}, {"id": "erste_hilfe", "label": "Erste Hilfe"}]}},
        {"question_text": "Medizinische Hinweise", "question_type": "text_input", "position": 6, "is_required": false, "metadata": {"multiline": true}},
        {"question_text": "Notfallkontakt Telefon", "question_type": "text_input", "position": 7, "is_required": true, "metadata": {}}
     ]'::jsonb,
     'a0000000-0000-0000-0000-000000000001')
ON CONFLICT (department, form_type, name) DO NOTHING;

-- Biber: Standard-Anmeldung (is_default = true)
INSERT INTO form_templates (id, name, department, form_type, is_default, template_config, created_by) VALUES
    ('c0000000-0000-0000-0000-000000000005',
     'Standard-Anmeldung Biber',
     'Biber',
     'registration',
     true,
     '[
        {"question_text": "Angaben zum Biber", "question_type": "section", "position": 0, "is_required": false, "metadata": {"subtitle": "Wird von den Eltern ausgefüllt"}},
        {"question_text": "Vorname & Name des Kindes", "question_type": "text_input", "position": 1, "is_required": true, "metadata": {}},
        {"question_text": "Geburtsdatum", "question_type": "text_input", "position": 2, "is_required": true, "metadata": {}},
        {"question_text": "Name Elternteil", "question_type": "text_input", "position": 3, "is_required": true, "metadata": {}},
        {"question_text": "Telefon", "question_type": "text_input", "position": 4, "is_required": true, "metadata": {}},
        {"question_text": "Darf fotografiert werden?", "question_type": "single_choice", "position": 5, "is_required": true, "metadata": {"choices": [{"id": "ja", "label": "Ja"}, {"id": "nein", "label": "Nein"}]}},
        {"question_text": "Bemerkungen", "question_type": "text_input", "position": 6, "is_required": false, "metadata": {"multiline": true}}
     ]'::jsonb,
     'a0000000-0000-0000-0000-000000000001')
ON CONFLICT (department, form_type, name) DO NOTHING;

-- Leiter: Lager-Anmeldung (kein Standard)
INSERT INTO form_templates (id, name, department, form_type, is_default, template_config, created_by) VALUES
    ('c0000000-0000-0000-0000-000000000006',
     'Lager-Anmeldung Leiter',
     'Leiter',
     'registration',
     false,
     '[
        {"question_text": "Lager-Anmeldung", "question_type": "section", "position": 0, "is_required": false, "metadata": {"subtitle": "Sommerlager 2026"}},
        {"question_text": "Vorname & Name", "question_type": "text_input", "position": 1, "is_required": true, "metadata": {}},
        {"question_text": "Verfügbarkeit", "question_type": "dropdown", "position": 2, "is_required": true, "metadata": {"choices": [{"id": "ganz", "label": "Ganzes Lager"}, {"id": "erste_haelfte", "label": "Erste Hälfte"}, {"id": "zweite_haelfte", "label": "Zweite Hälfte"}, {"id": "tageweise", "label": "Nur tageweise"}]}},
        {"question_text": "Funktion im Lager", "question_type": "single_choice", "position": 3, "is_required": true, "metadata": {"choices": [{"id": "lagerleitung", "label": "Lagerleitung"}, {"id": "kuechenchef", "label": "Küchenchef"}, {"id": "leiter", "label": "Leiter/in"}, {"id": "helfer", "label": "Helfer/in"}]}},
        {"question_text": "Kursbestätigungen", "question_type": "multiple_choice", "position": 4, "is_required": false, "metadata": {"choices": [{"id": "glk", "label": "GLK"}, {"id": "slk", "label": "SLK"}, {"id": "pano", "label": "Panorama"}, {"id": "lpk", "label": "LPK"}, {"id": "coach", "label": "Coach-Kurs"}]}},
        {"question_text": "Bemerkungen", "question_type": "text_input", "position": 5, "is_required": false, "metadata": {"multiline": true}}
     ]'::jsonb,
     'a0000000-0000-0000-0000-000000000001')
ON CONFLICT (department, form_type, name) DO NOTHING;

-- ── Test-Formulare für bestehende Aktivitäten ───────────────────────────────

-- Planwerte für Teilnehmende (neues Feld planned_participants_estimate)
UPDATE activities
SET planned_participants_estimate = CASE id
    WHEN 'b0000000-0000-0000-0000-000000000001' THEN 18
    WHEN 'b0000000-0000-0000-0000-000000000002' THEN 24
    WHEN 'b0000000-0000-0000-0000-000000000003' THEN 20
    WHEN 'b0000000-0000-0000-0000-000000000004' THEN 12
    WHEN 'b0000000-0000-0000-0000-000000000005' THEN 16
    WHEN 'b0000000-0000-0000-0000-000000000006' THEN 9
    WHEN 'b0000000-0000-0000-0000-000000000007' THEN 22
    WHEN 'b0000000-0000-0000-0000-000000000008' THEN 15
    WHEN 'b0000000-0000-0000-0000-000000000009' THEN 14
    WHEN 'b0000000-0000-0000-0000-000000000010' THEN 10
    WHEN 'b0000000-0000-0000-0000-000000000011' THEN 19
    WHEN 'b0000000-0000-0000-0000-000000000012' THEN 26
    WHEN 'b0000000-0000-0000-0000-000000000013' THEN 21
    WHEN 'b0000000-0000-0000-0000-000000000014' THEN 11
    ELSE planned_participants_estimate
END
WHERE id IN (
    'b0000000-0000-0000-0000-000000000001',
    'b0000000-0000-0000-0000-000000000002',
    'b0000000-0000-0000-0000-000000000003',
    'b0000000-0000-0000-0000-000000000004',
    'b0000000-0000-0000-0000-000000000005',
    'b0000000-0000-0000-0000-000000000006',
    'b0000000-0000-0000-0000-000000000007',
    'b0000000-0000-0000-0000-000000000008',
    'b0000000-0000-0000-0000-000000000009',
    'b0000000-0000-0000-0000-000000000010',
    'b0000000-0000-0000-0000-000000000011',
    'b0000000-0000-0000-0000-000000000012',
    'b0000000-0000-0000-0000-000000000013',
    'b0000000-0000-0000-0000-000000000014'
);

-- Persistierte Midata-/Wetter-Snapshots für Freeze-Tests
-- Aktivität 001: vollständiger Snapshot vorhanden (soll nach Aktivitätstag fix angezeigt werden)
UPDATE activities
SET
    midata_children_value = 27,
    midata_children_recorded_at = NOW() - INTERVAL '2 days',
    weather_snapshot = '{
        "available": true,
        "mode": "forecast",
        "temperature_c": 14.8,
        "season": null,
        "point_name": "Zug, Neustadt",
        "postal_code": "6300",
        "source": "meteoswiss",
        "note": "Seed snapshot for frozen-weather test"
    }'::jsonb,
    weather_recorded_at = NOW() - INTERVAL '2 days'
WHERE id = 'b0000000-0000-0000-0000-000000000001';

-- Aktivität 014: nur Midata-Snapshot vorhanden (Wetter fehlt absichtlich)
UPDATE activities
SET
    midata_children_value = 12,
    midata_children_recorded_at = NOW() - INTERVAL '15 days',
    weather_location = '6300 Zug',
    weather_snapshot = NULL,
    weather_recorded_at = NULL
WHERE id = 'b0000000-0000-0000-0000-000000000014';

UPDATE activities
SET weather_location = '9050 Appenzell'
WHERE id = 'b0000000-0000-0000-0000-000000000007';

-- Testformular + Antworten für Statistik (Anmeldungen / Abmeldungen)
-- Ziel: Activity-Form-Statistik liefert realistische Werte inkl. expected_current.
WITH upsert_form AS (
    INSERT INTO signup_forms (id, activity_id, public_slug, form_type, title, created_by)
    VALUES (
        'd0000000-0000-0000-0000-000000000001',
        'b0000000-0000-0000-0000-000000000002',
        'pfadi-seilbruecke-test',
        'registration',
        'An-/Abmeldung Seilbruecke (Seed)',
        'a0000000-0000-0000-0000-000000000001'
    )
    ON CONFLICT (activity_id) DO UPDATE
    SET form_type = EXCLUDED.form_type,
        title = EXCLUDED.title,
        created_by = EXCLUDED.created_by,
        updated_at = NOW()
    RETURNING id
),
target_form AS (
    SELECT id FROM upsert_form
    UNION ALL
    SELECT id FROM signup_forms WHERE activity_id = 'b0000000-0000-0000-0000-000000000002'
    LIMIT 1
)
INSERT INTO form_questions (id, form_id, question_text, question_type, position, is_required, metadata)
SELECT *
FROM (
    SELECT
        'd0000000-0000-0000-0000-000000000011'::uuid,
        (SELECT id FROM target_form),
        'Name Kind',
        'text_input',
        1,
        true,
        '{}'::jsonb
    UNION ALL
    SELECT
        'd0000000-0000-0000-0000-000000000012'::uuid,
        (SELECT id FROM target_form),
        'Verpflegung',
        'single_choice',
        2,
        true,
        '{"choices":[{"id":"normal","label":"Normal"},{"id":"vegetarisch","label":"Vegetarisch"},{"id":"vegan","label":"Vegan"}]}'::jsonb
    UNION ALL
    SELECT
        'd0000000-0000-0000-0000-000000000013'::uuid,
        (SELECT id FROM target_form),
        'Bemerkungen',
        'text_input',
        3,
        false,
        '{"multiline":true}'::jsonb
) q(id, form_id, question_text, question_type, position, is_required, metadata)
ON CONFLICT (id) DO UPDATE
SET question_text = EXCLUDED.question_text,
    question_type = EXCLUDED.question_type,
    position = EXCLUDED.position,
    is_required = EXCLUDED.is_required,
    metadata = EXCLUDED.metadata;

INSERT INTO form_responses (id, form_id, submission_mode, submitted_at, user_agent, ip_address)
SELECT
    r.id,
    sf.id,
    r.submission_mode,
    NOW() - r.delta,
    'seed/test-suite',
    '127.0.0.1'
FROM signup_forms sf
JOIN (
    VALUES
        ('d1000000-0000-0000-0000-000000000001'::uuid, 'registration'::text, INTERVAL '9 days'),
        ('d1000000-0000-0000-0000-000000000002'::uuid, 'registration'::text, INTERVAL '8 days'),
        ('d1000000-0000-0000-0000-000000000003'::uuid, 'registration'::text, INTERVAL '7 days'),
        ('d1000000-0000-0000-0000-000000000004'::uuid, 'registration'::text, INTERVAL '6 days'),
        ('d1000000-0000-0000-0000-000000000005'::uuid, 'registration'::text, INTERVAL '5 days'),
        ('d1000000-0000-0000-0000-000000000006'::uuid, 'registration'::text, INTERVAL '4 days'),
        ('d1000000-0000-0000-0000-000000000007'::uuid, 'registration'::text, INTERVAL '3 days'),
        ('d1000000-0000-0000-0000-000000000008'::uuid, 'registration'::text, INTERVAL '2 days'),
        ('d1000000-0000-0000-0000-000000000009'::uuid, 'registration'::text, INTERVAL '36 hours'),
        ('d1000000-0000-0000-0000-000000000010'::uuid, 'registration'::text, INTERVAL '12 hours')
    ) AS r(id, submission_mode, delta)
    ON TRUE
WHERE sf.activity_id = 'b0000000-0000-0000-0000-000000000002'
ON CONFLICT (id) DO NOTHING;

INSERT INTO response_answers (id, response_id, question_id, answer_value)
VALUES
    ('d2000000-0000-0000-0000-000000000001', 'd1000000-0000-0000-0000-000000000001', 'd0000000-0000-0000-0000-000000000011', 'Mila'),
    ('d2000000-0000-0000-0000-000000000002', 'd1000000-0000-0000-0000-000000000001', 'd0000000-0000-0000-0000-000000000012', 'normal'),
    ('d2000000-0000-0000-0000-000000000003', 'd1000000-0000-0000-0000-000000000002', 'd0000000-0000-0000-0000-000000000011', 'Noah'),
    ('d2000000-0000-0000-0000-000000000004', 'd1000000-0000-0000-0000-000000000002', 'd0000000-0000-0000-0000-000000000012', 'vegetarisch'),
    ('d2000000-0000-0000-0000-000000000005', 'd1000000-0000-0000-0000-000000000003', 'd0000000-0000-0000-0000-000000000011', 'Lina'),
    ('d2000000-0000-0000-0000-000000000006', 'd1000000-0000-0000-0000-000000000003', 'd0000000-0000-0000-0000-000000000012', 'normal'),
    ('d2000000-0000-0000-0000-000000000007', 'd1000000-0000-0000-0000-000000000004', 'd0000000-0000-0000-0000-000000000011', 'Jonas'),
    ('d2000000-0000-0000-0000-000000000008', 'd1000000-0000-0000-0000-000000000004', 'd0000000-0000-0000-0000-000000000012', 'vegan'),
    ('d2000000-0000-0000-0000-000000000009', 'd1000000-0000-0000-0000-000000000005', 'd0000000-0000-0000-0000-000000000011', 'Lea'),
    ('d2000000-0000-0000-0000-000000000010', 'd1000000-0000-0000-0000-000000000005', 'd0000000-0000-0000-0000-000000000012', 'normal'),
    ('d2000000-0000-0000-0000-000000000011', 'd1000000-0000-0000-0000-000000000006', 'd0000000-0000-0000-0000-000000000011', 'Nico'),
    ('d2000000-0000-0000-0000-000000000012', 'd1000000-0000-0000-0000-000000000006', 'd0000000-0000-0000-0000-000000000012', 'vegetarisch'),
    ('d2000000-0000-0000-0000-000000000013', 'd1000000-0000-0000-0000-000000000007', 'd0000000-0000-0000-0000-000000000011', 'Timo'),
    ('d2000000-0000-0000-0000-000000000014', 'd1000000-0000-0000-0000-000000000007', 'd0000000-0000-0000-0000-000000000012', 'normal'),
    ('d2000000-0000-0000-0000-000000000015', 'd1000000-0000-0000-0000-000000000008', 'd0000000-0000-0000-0000-000000000011', 'Sina'),
    ('d2000000-0000-0000-0000-000000000016', 'd1000000-0000-0000-0000-000000000008', 'd0000000-0000-0000-0000-000000000012', 'normal'),
    ('d2000000-0000-0000-0000-000000000017', 'd1000000-0000-0000-0000-000000000009', 'd0000000-0000-0000-0000-000000000011', 'Noah'),
    ('d2000000-0000-0000-0000-000000000018', 'd1000000-0000-0000-0000-000000000009', 'd0000000-0000-0000-0000-000000000013', 'Ferien'),
    ('d2000000-0000-0000-0000-000000000019', 'd1000000-0000-0000-0000-000000000010', 'd0000000-0000-0000-0000-000000000011', 'Jonas'),
    ('d2000000-0000-0000-0000-000000000020', 'd1000000-0000-0000-0000-000000000010', 'd0000000-0000-0000-0000-000000000013', 'Krankheit')
ON CONFLICT (id) DO NOTHING;

-- Zusätzliche historische Aktivitäten mit Antworten für Planwert-Schätzung
-- Die neue Schätzung nutzt /form/stats ähnlicher vergangener Aktivitäten.
INSERT INTO activities (id, title, date, start_time, end_time, goal, location, responsible, department, material, tn_material, siko_text, bad_weather_info)
VALUES
    ('b0000000-0000-0000-0000-000000000015',
     'Pfadi-Postenlauf Frühling',
     CURRENT_DATE - INTERVAL '28 days',
     '13:30', '16:30',
     'Postenarbeit und Teamkoordination vertiefen',
     'Waldlichtung Hüttenberg',
     ARRAY['a0000000-0000-0000-0000-000000000003', 'a0000000-0000-0000-0000-000000000002'],
     'Pfadi',
     '[{"name":"Postenkarten","responsible":["a0000000-0000-0000-0000-000000000003"]},{"name":"Kompassset","responsible":[]}]'::jsonb,
    '["Wasserflasche", "Notizblock"]'::jsonb,
     NULL,
     NULL),
    ('b0000000-0000-0000-0000-000000000016',
     'Wölfe-Spielnachmittag',
     CURRENT_DATE - INTERVAL '21 days',
     '14:00', '16:00',
     'Bewegungsspiele und Gruppenstärkung',
     'Schulhaus Dorf',
     ARRAY['a0000000-0000-0000-0000-000000000004'],
     'Wölfe',
     '[{"name":"Ballset","responsible":["a0000000-0000-0000-0000-000000000004"]},{"name":"Markierungshütchen","responsible":[]}]'::jsonb,
    '["Bewegliche Kleidung"]'::jsonb,
     NULL,
     NULL),
    ('b0000000-0000-0000-0000-000000000017',
     'Pio-Outdoortraining',
     CURRENT_DATE - INTERVAL '35 days',
     '10:00', '15:00',
     'Outdoor-Kompetenzen in Teams trainieren',
     'Pfadiheim Hüetli',
     ARRAY['a0000000-0000-0000-0000-000000000005'],
     'Pio',
     '[{"name":"Kocher","responsible":["a0000000-0000-0000-0000-000000000005"]},{"name":"Seiltechnik-Set","responsible":[]}]'::jsonb,
    '["Kletterkleidung", "Helm"]'::jsonb,
     NULL,
     NULL),
    ('b0000000-0000-0000-0000-000000000018',
     'Biber-Werkstatt',
     CURRENT_DATE - INTERVAL '27 days',
     '14:00', '16:00',
     'Kreative Bastelposten und gemeinsames Spielen',
     'Gemeindesaal',
     ARRAY['a0000000-0000-0000-0000-000000000006'],
     'Biber',
     '[{"name":"Bastelmaterial","responsible":["a0000000-0000-0000-0000-000000000006"]},{"name":"Farbstifte","responsible":[]}]'::jsonb,
    '["Schürze", "Wechselkleidung"]'::jsonb,
     NULL,
     NULL)
ON CONFLICT (id) DO NOTHING;

INSERT INTO signup_forms (id, activity_id, public_slug, form_type, title, created_by)
VALUES
    ('e0000000-0000-0000-0000-000000000001', 'b0000000-0000-0000-0000-000000000015', 'pfadi-postenlauf-fruehling', 'registration', 'An-/Abmeldung Postenlauf', 'a0000000-0000-0000-0000-000000000001'),
    ('e0000000-0000-0000-0000-000000000002', 'b0000000-0000-0000-0000-000000000016', 'woelfe-spielnachmittag', 'registration', 'An-/Abmeldung Spielnachmittag', 'a0000000-0000-0000-0000-000000000001'),
    ('e0000000-0000-0000-0000-000000000003', 'b0000000-0000-0000-0000-000000000017', 'pio-outdoortraining', 'registration', 'An-/Abmeldung Outdoortraining', 'a0000000-0000-0000-0000-000000000001'),
    ('e0000000-0000-0000-0000-000000000004', 'b0000000-0000-0000-0000-000000000018', 'biber-werkstatt', 'registration', 'An-/Abmeldung Biber-Werkstatt', 'a0000000-0000-0000-0000-000000000001')
ON CONFLICT (activity_id) DO UPDATE
SET form_type = EXCLUDED.form_type,
    title = EXCLUDED.title,
    created_by = EXCLUDED.created_by,
    updated_at = NOW();

INSERT INTO form_responses (id, form_id, submission_mode, submitted_at, user_agent, ip_address)
SELECT
    r.id,
    sf.id,
    r.submission_mode,
    NOW() - r.delta,
    'seed/estimate-tests',
    '127.0.0.1'
FROM signup_forms sf
JOIN (
    VALUES
        ('b0000000-0000-0000-0000-000000000015'::uuid, 'e1000000-0000-0000-0000-000000000001'::uuid, 'registration'::text, INTERVAL '26 days'),
        ('b0000000-0000-0000-0000-000000000015'::uuid, 'e1000000-0000-0000-0000-000000000002'::uuid, 'registration'::text, INTERVAL '25 days'),
        ('b0000000-0000-0000-0000-000000000015'::uuid, 'e1000000-0000-0000-0000-000000000003'::uuid, 'registration'::text, INTERVAL '24 days'),
        ('b0000000-0000-0000-0000-000000000015'::uuid, 'e1000000-0000-0000-0000-000000000004'::uuid, 'registration'::text, INTERVAL '23 days'),

        ('b0000000-0000-0000-0000-000000000016'::uuid, 'e1000000-0000-0000-0000-000000000005'::uuid, 'registration'::text, INTERVAL '20 days'),
        ('b0000000-0000-0000-0000-000000000016'::uuid, 'e1000000-0000-0000-0000-000000000006'::uuid, 'registration'::text, INTERVAL '19 days'),
        ('b0000000-0000-0000-0000-000000000016'::uuid, 'e1000000-0000-0000-0000-000000000007'::uuid, 'registration'::text, INTERVAL '18 days'),
        ('b0000000-0000-0000-0000-000000000016'::uuid, 'e1000000-0000-0000-0000-000000000008'::uuid, 'registration'::text, INTERVAL '17 days'),

        ('b0000000-0000-0000-0000-000000000017'::uuid, 'e1000000-0000-0000-0000-000000000009'::uuid, 'registration'::text, INTERVAL '33 days'),
        ('b0000000-0000-0000-0000-000000000017'::uuid, 'e1000000-0000-0000-0000-000000000010'::uuid, 'registration'::text, INTERVAL '32 days'),
        ('b0000000-0000-0000-0000-000000000017'::uuid, 'e1000000-0000-0000-0000-000000000011'::uuid, 'registration'::text, INTERVAL '31 days'),

        ('b0000000-0000-0000-0000-000000000018'::uuid, 'e1000000-0000-0000-0000-000000000012'::uuid, 'registration'::text, INTERVAL '25 days'),
        ('b0000000-0000-0000-0000-000000000018'::uuid, 'e1000000-0000-0000-0000-000000000013'::uuid, 'registration'::text, INTERVAL '24 days'),
        ('b0000000-0000-0000-0000-000000000018'::uuid, 'e1000000-0000-0000-0000-000000000014'::uuid, 'registration'::text, INTERVAL '23 days'),
        ('b0000000-0000-0000-0000-000000000018'::uuid, 'e1000000-0000-0000-0000-000000000015'::uuid, 'registration'::text, INTERVAL '22 days'),
        ('b0000000-0000-0000-0000-000000000018'::uuid, 'e1000000-0000-0000-0000-000000000016'::uuid, 'registration'::text, INTERVAL '21 days')
) AS r(activity_id, id, submission_mode, delta)
    ON sf.activity_id = r.activity_id
ON CONFLICT (id) DO NOTHING;

-- Für alle vergangenen Aktivitäten: Formular sicherstellen und konsistente Testdaten
-- Ziel: jede vergangene Aktivität hat ein Formular mit exakt 24 Responses,
--       wobei submission_mode immer form_type entspricht.
INSERT INTO signup_forms (id, activity_id, public_slug, form_type, title, created_by)
SELECT
    (
        substr(md5('seed-form:' || a.id::text), 1, 8) || '-' ||
        substr(md5('seed-form:' || a.id::text), 9, 4) || '-' ||
        substr(md5('seed-form:' || a.id::text), 13, 4) || '-' ||
        substr(md5('seed-form:' || a.id::text), 17, 4) || '-' ||
        substr(md5('seed-form:' || a.id::text), 21, 12)
    )::uuid,
    a.id,
    'seed-' || replace(a.id::text, '-', ''),
    'registration',
    'Seed-Formular ' || a.title,
    'a0000000-0000-0000-0000-000000000001'
FROM activities a
WHERE a.date < CURRENT_DATE
ON CONFLICT (activity_id) DO UPDATE
SET form_type = EXCLUDED.form_type,
    title = EXCLUDED.title,
    created_by = EXCLUDED.created_by,
    updated_at = NOW();

DELETE FROM response_answers
WHERE response_id IN (
    SELECT fr.id
    FROM form_responses fr
    JOIN signup_forms sf ON sf.id = fr.form_id
    JOIN activities a ON a.id = sf.activity_id
    WHERE a.date < CURRENT_DATE
);

DELETE FROM form_responses
WHERE form_id IN (
    SELECT sf.id
    FROM signup_forms sf
    JOIN activities a ON a.id = sf.activity_id
    WHERE a.date < CURRENT_DATE
);

INSERT INTO form_responses (id, form_id, submission_mode, submitted_at, user_agent, ip_address)
SELECT
    (
        substr(md5('seed-response:' || sf.id::text || ':' || gs.n::text), 1, 8) || '-' ||
        substr(md5('seed-response:' || sf.id::text || ':' || gs.n::text), 9, 4) || '-' ||
        substr(md5('seed-response:' || sf.id::text || ':' || gs.n::text), 13, 4) || '-' ||
        substr(md5('seed-response:' || sf.id::text || ':' || gs.n::text), 17, 4) || '-' ||
        substr(md5('seed-response:' || sf.id::text || ':' || gs.n::text), 21, 12)
    )::uuid,
    sf.id,
    sf.form_type,
    (a.date::timestamp + a.start_time::time) - ((25 - gs.n) * INTERVAL '1 hour'),
    'seed/estimate-window',
    '127.0.0.1'
FROM signup_forms sf
JOIN activities a ON a.id = sf.activity_id
CROSS JOIN generate_series(1, 24) AS gs(n)
WHERE a.date < CURRENT_DATE
ON CONFLICT (id) DO NOTHING;

-- ── Lagerplanung (Beispiel-Lager) ──────────────────────────────────────────
-- Zwei Lager mit Programm, Team und Material, damit man die Lagerplanung
-- unter /camp direkt ausprobieren kann. Daten liegen relativ zu heute.

INSERT INTO camps (id, title, short_title, motto, department, address_name, address_street, address_zipcode, address_city, created_by) VALUES
    ('406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'Pfadilager – Piraten', 'Pfadilager', 'Die Schatzinsel', 'Pfadi', 'Lagerhaus Sonnenberg', 'Bergstrasse 12', '3765', 'Oberwil im Simmental', 'a0000000-0000-0000-0000-000000000002')
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_members (camp_id, user_id, role) VALUES
    ('406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'a0000000-0000-0000-0000-000000000001', 'manager'),
    ('406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'a0000000-0000-0000-0000-000000000002', 'manager'),
    ('406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'a0000000-0000-0000-0000-000000000003', 'member'),
    ('406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'a0000000-0000-0000-0000-000000000005', 'guest')
ON CONFLICT DO NOTHING;

INSERT INTO camp_periods (id, camp_id, description, start_date, end_date) VALUES
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'Hauptlager', CURRENT_DATE + 30, CURRENT_DATE + 36)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_categories (id, camp_id, short, name, color, numbering_style, position) VALUES
    ('b75bdb69-a537-5bbf-bbef-dfeb0f4e6da3', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'ES', 'Essen', '#bdbdbd', '-', 0),
    ('79a65777-8b81-589f-a75e-a9588693b8a4', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'LA', 'Lageraktivität', '#ff9800', 'A', 1),
    ('7e74ca1a-b11b-5c05-b9e8-b90e0de4d411', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'LP', 'Lagerprogramm', '#90b7e4', '1', 2),
    ('04fa73ff-9c25-5305-9144-afdc308b6994', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'LS', 'Lagersport', '#4caf50', '1', 3)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_progress_labels (id, camp_id, title, position) VALUES
    ('2c5933e0-d58a-537d-82be-317dd234c8a8', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'In Planung', 0),
    ('3b5ec51e-1191-5922-be59-2b0e1bd4ac71', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'Geplant', 1),
    ('699fe4f0-910a-5dd9-9832-1b8ecb34be4b', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'Lagerleitung OK', 2)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_material_lists (id, camp_id, name) VALUES
    ('dce9196c-70a1-50b1-b7ab-66c43f78c369', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'Packliste'),
    ('69d7b577-e115-5dc0-a97e-78b951259385', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'Einkauf')
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_activities (id, camp_id, category_id, progress_label_id, title, location, story, safety, notes, storyboard) VALUES
    ('7e156fdb-bc12-58b0-b725-42a03e834714', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'b75bdb69-a537-5bbf-bbef-dfeb0f4e6da3', '699fe4f0-910a-5dd9-9832-1b8ecb34be4b', 'Zmorge', '', '', '', '', '[]'::jsonb),
    ('2d637ddb-babc-51a0-9396-78be7e1cabad', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'b75bdb69-a537-5bbf-bbef-dfeb0f4e6da3', '699fe4f0-910a-5dd9-9832-1b8ecb34be4b', 'Zmittag', '', '', '', '', '[]'::jsonb),
    ('457c5912-f777-5e6b-82bc-51b4143010b7', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'b75bdb69-a537-5bbf-bbef-dfeb0f4e6da3', '699fe4f0-910a-5dd9-9832-1b8ecb34be4b', 'Znacht', '', '', '', '', '[]'::jsonb),
    ('83c61677-72ff-52b4-9165-9666f858aaf1', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e74ca1a-b11b-5c05-b9e8-b90e0de4d411', '699fe4f0-910a-5dd9-9832-1b8ecb34be4b', 'Anreise und Lagereröffnung', 'Bahnhof Oberwil', 'Eine Flaschenpost ruft die Crew zusammen: Kapitän Rotbart sucht Matrosen für die Fahrt zur Schatzinsel.', '', '', '[{"time": "09:30", "text": "Treffpunkt Bahnhof, Präsenz", "responsible": "Stufen Leiter"}, {"time": "10:00", "text": "Marsch zum Lagerhaus", "responsible": ""}, {"time": "11:00", "text": "Flaschenpost und Lagereröffnung", "responsible": "Leiter Eins"}]'::jsonb),
    ('dacd8efd-3800-533b-8978-062b370ae1f8', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '04fa73ff-9c25-5305-9144-afdc308b6994', '3b5ec51e-1191-5922-be59-2b0e1bd4ac71', 'Seeräuber-Olympiade', 'Wiese hinter dem Lagerhaus', '', 'Sonnenschutz und genügend Wasser; Posten nicht am Bachufer.', '', '[{"time": "14:00", "text": "Einwärmen und Gruppen bilden", "responsible": ""}, {"time": "14:20", "text": "Postenlauf: Fass-Rollen, Seilziehen, Kanonenkugel-Weitwurf", "responsible": "Leiter Eins"}, {"time": "16:30", "text": "Rangverkündigung", "responsible": ""}]'::jsonb),
    ('37ec973c-815e-5f9e-9215-7a688982665b', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '79a65777-8b81-589f-a75e-a9588693b8a4', '3b5ec51e-1191-5922-be59-2b0e1bd4ac71', 'Pionierbau Piratenschiff', '', '', 'Nur Leitende sägen; Handschuhe beim Bünden.', '', '[]'::jsonb),
    ('0f2138bb-94b5-5198-8845-4856e84f9d59', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '79a65777-8b81-589f-a75e-a9588693b8a4', '2c5933e0-d58a-537d-82be-317dd234c8a8', 'Schatzsuche im Wald', 'Sonnenbergwald', 'Die Karte ist zerrissen; die Crew muss die Teile bei den Inselbewohnern zurückgewinnen.', '', '', '[]'::jsonb),
    ('d4747e98-98a0-516e-9817-0928154d0c1e', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '04fa73ff-9c25-5305-9144-afdc308b6994', '3b5ec51e-1191-5922-be59-2b0e1bd4ac71', 'Baden am Bergsee', 'Seebad Oberwil', '', 'Nur mit Brevet-Leitenden; Badezone abgesteckt; Zählappell vor und nach dem Baden.', '', '[]'::jsonb),
    ('cb332cab-beb4-5f32-be8b-95aa1d21047c', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e74ca1a-b11b-5c05-b9e8-b90e0de4d411', '3b5ec51e-1191-5922-be59-2b0e1bd4ac71', 'Lagerfeuer und Seemannslieder', 'Feuerstelle', '', '', '', '[]'::jsonb),
    ('db36046a-366c-57ee-b2fb-99547b2c6ab4', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '79a65777-8b81-589f-a75e-a9588693b8a4', '2c5933e0-d58a-537d-82be-317dd234c8a8', 'Piratengericht', '', '', '', '', '[]'::jsonb),
    ('f74ed87b-8fed-559d-bdf7-cc973b67a0cc', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e74ca1a-b11b-5c05-b9e8-b90e0de4d411', '2c5933e0-d58a-537d-82be-317dd234c8a8', 'Bunter Abend', '', '', '', 'Gruppen bereiten je eine Nummer vor.', '[]'::jsonb),
    ('8f6cfe33-3fae-5118-9b11-1fab06313cac', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '79a65777-8b81-589f-a75e-a9588693b8a4', '3b5ec51e-1191-5922-be59-2b0e1bd4ac71', 'Zweitageswanderung', '', '', '', '', '[]'::jsonb),
    ('738dfc56-d127-535f-add6-e4f38c36dfc4', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e74ca1a-b11b-5c05-b9e8-b90e0de4d411', '3b5ec51e-1191-5922-be59-2b0e1bd4ac71', 'Abbau und Heimreise', '', '', '', '', '[]'::jsonb)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_schedule_entries (id, camp_id, activity_id, period_id, start_offset, end_offset) VALUES
    ('26754395-37ed-57e8-8221-c116acc7998b', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e156fdb-bc12-58b0-b725-42a03e834714', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 1890, 1935),
    ('06a2c438-fb3a-5e13-954b-b9744c4f7eaf', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e156fdb-bc12-58b0-b725-42a03e834714', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 3330, 3375),
    ('6405d49b-be20-5b26-9752-c18e7ce2ef01', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e156fdb-bc12-58b0-b725-42a03e834714', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 4770, 4815),
    ('e9885fd2-b39c-57dc-b434-fda0a5cafca8', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e156fdb-bc12-58b0-b725-42a03e834714', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 6210, 6255),
    ('61f4def8-17c3-55d4-bb89-8c467005fbdf', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e156fdb-bc12-58b0-b725-42a03e834714', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 7650, 7695),
    ('37c3fcb7-be3e-5eff-ae3f-7ffb82a50492', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '7e156fdb-bc12-58b0-b725-42a03e834714', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 9090, 9135),
    ('b759791b-1e18-54e6-a4d4-127e8622371a', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '2d637ddb-babc-51a0-9396-78be7e1cabad', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 720, 780),
    ('2aaab634-9a96-5360-9ce8-c4d405521fc3', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '2d637ddb-babc-51a0-9396-78be7e1cabad', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 2160, 2220),
    ('cffe8ad0-e7fe-5701-998c-f691052238e8', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '2d637ddb-babc-51a0-9396-78be7e1cabad', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 3600, 3660),
    ('5a96e641-4eee-5f4a-8652-de0f6f6d1c25', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '2d637ddb-babc-51a0-9396-78be7e1cabad', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 6480, 6540),
    ('26effe23-b936-5814-b7a3-6a8cbb00fd3f', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '457c5912-f777-5e6b-82bc-51b4143010b7', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 1080, 1140),
    ('9cc2b133-0b61-51a8-ba04-e04840c1043f', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '457c5912-f777-5e6b-82bc-51b4143010b7', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 2520, 2580),
    ('04abeb53-cdad-54d5-b39d-6713c375d438', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '457c5912-f777-5e6b-82bc-51b4143010b7', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 3960, 4020),
    ('b8812913-41b3-5bcd-8362-b6f5659d689f', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '457c5912-f777-5e6b-82bc-51b4143010b7', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 5400, 5460),
    ('3b25cb5d-e115-5793-97f7-f93b5f090966', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '457c5912-f777-5e6b-82bc-51b4143010b7', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 6840, 6900),
    ('f4d11049-386e-540f-af2d-ed36fe84db7f', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '457c5912-f777-5e6b-82bc-51b4143010b7', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 8280, 8340),
    ('4958a76b-77d7-5bf4-8cbb-4bc40cdb7086', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '83c61677-72ff-52b4-9165-9666f858aaf1', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 570, 690),
    ('76d8525f-fa75-59f3-be17-68b4ca344289', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dacd8efd-3800-533b-8978-062b370ae1f8', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 2280, 2460),
    ('3e63b05b-c045-5dbe-8aff-3a5d1ee0b9e9', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '37ec973c-815e-5f9e-9215-7a688982665b', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 1980, 2145),
    ('50fa61d7-eb54-5f81-b2a3-d0d6d614fc2d', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '37ec973c-815e-5f9e-9215-7a688982665b', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 3420, 3585),
    ('07bfc869-8c37-5ec9-bd10-291b807e38f2', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '0f2138bb-94b5-5198-8845-4856e84f9d59', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 4860, 5310),
    ('5174d197-2906-56cb-8c40-57317ddda9ea', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'd4747e98-98a0-516e-9817-0928154d0c1e', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 6600, 6750),
    ('8282bfeb-dc9f-5504-9939-65a55536ee76', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'cb332cab-beb4-5f32-be8b-95aa1d21047c', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 1200, 1290),
    ('88ca56ff-0ed8-56e7-b7ee-7a1365c03f5a', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'cb332cab-beb4-5f32-be8b-95aa1d21047c', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 4080, 4170),
    ('cfcc8cf1-1bf0-596e-9c99-ef96d21b8a5d', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'cb332cab-beb4-5f32-be8b-95aa1d21047c', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 8400, 8490),
    ('c902ec13-7e60-5239-acbd-a46eba5a5240', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'db36046a-366c-57ee-b2fb-99547b2c6ab4', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 6300, 6465),
    ('5a43df45-28be-52fc-85b4-addc6d976d11', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'f74ed87b-8fed-559d-bdf7-cc973b67a0cc', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 6960, 7080),
    ('df51b115-4a10-58bf-b77a-049546534c56', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '8f6cfe33-3fae-5118-9b11-1fab06313cac', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 7710, 8220),
    ('09dd0e02-a404-5205-9b27-ba9772551677', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '738dfc56-d127-535f-add6-e4f38c36dfc4', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 9120, 9480)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_activity_responsibles (activity_id, user_id) VALUES
    ('7e156fdb-bc12-58b0-b725-42a03e834714', 'a0000000-0000-0000-0000-000000000003'),
    ('83c61677-72ff-52b4-9165-9666f858aaf1', 'a0000000-0000-0000-0000-000000000002'),
    ('dacd8efd-3800-533b-8978-062b370ae1f8', 'a0000000-0000-0000-0000-000000000003'),
    ('37ec973c-815e-5f9e-9215-7a688982665b', 'a0000000-0000-0000-0000-000000000002'),
    ('37ec973c-815e-5f9e-9215-7a688982665b', 'a0000000-0000-0000-0000-000000000003'),
    ('0f2138bb-94b5-5198-8845-4856e84f9d59', 'a0000000-0000-0000-0000-000000000003'),
    ('d4747e98-98a0-516e-9817-0928154d0c1e', 'a0000000-0000-0000-0000-000000000002'),
    ('cb332cab-beb4-5f32-be8b-95aa1d21047c', 'a0000000-0000-0000-0000-000000000003'),
    ('f74ed87b-8fed-559d-bdf7-cc973b67a0cc', 'a0000000-0000-0000-0000-000000000005'),
    ('8f6cfe33-3fae-5118-9b11-1fab06313cac', 'a0000000-0000-0000-0000-000000000002'),
    ('738dfc56-d127-535f-add6-e4f38c36dfc4', 'a0000000-0000-0000-0000-000000000002'),
    ('738dfc56-d127-535f-add6-e4f38c36dfc4', 'a0000000-0000-0000-0000-000000000003')
ON CONFLICT DO NOTHING;

INSERT INTO camp_material_items (id, camp_id, list_id, activity_id, period_id, article, quantity, unit, done) VALUES
    ('62e4ff92-9f59-5418-9937-8718cd4a0197', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '69d7b577-e115-5dc0-a97e-78b951259385', '7e156fdb-bc12-58b0-b725-42a03e834714', NULL, 'Brot', 4, 'kg', false),
    ('cfb1b8cd-b1aa-5634-9359-62c0ddce3748', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '69d7b577-e115-5dc0-a97e-78b951259385', '7e156fdb-bc12-58b0-b725-42a03e834714', NULL, 'Konfitüre', 3, 'Gläser', false),
    ('09b92558-aee1-5c15-bfec-eed0d16fba18', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '69d7b577-e115-5dc0-a97e-78b951259385', '7e156fdb-bc12-58b0-b725-42a03e834714', NULL, 'Milch', 12, 'l', false),
    ('c6ca2e63-bed3-5844-8d25-3e6d0eceff96', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', '83c61677-72ff-52b4-9165-9666f858aaf1', NULL, 'Flaschenpost', 1, 'Stk', false),
    ('42b4aee6-29a8-57d8-a395-bd0bd12cbc9d', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', '83c61677-72ff-52b4-9165-9666f858aaf1', NULL, 'Piratenflagge', 1, 'Stk', false),
    ('ae566dcc-1214-56f6-af7a-6e52e3e3e269', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', 'dacd8efd-3800-533b-8978-062b370ae1f8', NULL, 'Seil 20 m', 1, 'Stk', false),
    ('8c7a1aa9-cca4-52fe-abe6-824c59f6d52d', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', 'dacd8efd-3800-533b-8978-062b370ae1f8', NULL, 'Bälle', 6, 'Stk', false),
    ('f91d88fd-d819-5dab-861e-67a371078e47', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', '37ec973c-815e-5f9e-9215-7a688982665b', NULL, 'Rundhölzer', 30, 'Stk', false),
    ('8525360a-375f-511c-86ce-2611c6a63c3f', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', '37ec973c-815e-5f9e-9215-7a688982665b', NULL, 'Sisalschnur', 10, 'Rollen', false),
    ('8cda0322-0c64-5861-a8d6-793c011838a1', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', '37ec973c-815e-5f9e-9215-7a688982665b', NULL, 'Handschuhe', 12, 'Paar', false),
    ('4a519559-e6c8-5daa-97b1-b4f842a9a97a', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', '0f2138bb-94b5-5198-8845-4856e84f9d59', NULL, 'Schatzkiste', 1, 'Stk', false),
    ('33bfcd02-3241-53c5-800d-bdb108123f92', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '69d7b577-e115-5dc0-a97e-78b951259385', '0f2138bb-94b5-5198-8845-4856e84f9d59', NULL, 'Goldtaler (Schoggi)', 2, 'kg', false),
    ('b39907ac-d1fa-5f79-b1f3-9d2ac3266dff', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', 'cb332cab-beb4-5f32-be8b-95aa1d21047c', NULL, 'Liederbüechli', 20, 'Stk', false),
    ('1b80a3fb-5f99-5a99-a1b9-3e1be58bf375', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '69d7b577-e115-5dc0-a97e-78b951259385', 'cb332cab-beb4-5f32-be8b-95aa1d21047c', NULL, 'Cervelats', 25, 'Stk', false)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_day_responsibles (period_id, day_offset, user_id) VALUES
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', 0, 'a0000000-0000-0000-0000-000000000002'),
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', 1, 'a0000000-0000-0000-0000-000000000003'),
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', 2, 'a0000000-0000-0000-0000-000000000002'),
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', 3, 'a0000000-0000-0000-0000-000000000003'),
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', 4, 'a0000000-0000-0000-0000-000000000002'),
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', 5, 'a0000000-0000-0000-0000-000000000003'),
    ('80dcdf30-eaad-56b6-82a7-4e624b207eba', 6, 'a0000000-0000-0000-0000-000000000002')
ON CONFLICT DO NOTHING;

INSERT INTO camp_posts (id, camp_id, period_id, day_offset, kind, title, blocks, created_by) VALUES
    ('f985ff06-8432-50f9-bbba-bd7ee6e0f3e1', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 0, 'draht', 'Expeditionsprotokoll 01: Leinen los!', '[{"type": "text", "html": "<ul><li><b>Standort:</b> Lagerhaus am See</li><li><b>Wetter:</b> sonnig, leichter Westwind</li><li><b>Stimmung:</b> aufgeregt und voller Tatendrang</li></ul><h3>Logbuch-Eintrag:</h3><p>Alle sind gut im Lagerhaus angekommen. Nach der Flaschenpost von Kapitän Rotbart haben sich die Crews gebildet und ihre Kojen bezogen.</p><p>Zum Znacht gab es Spaghetti, danach sangen wir am Lagerfeuer die ersten Seemannslieder. 🏴‍☠️</p><blockquote>Wer den Schatz finden will, muss zuerst seine Crew finden. – Kapitän Rotbart</blockquote><p><i>Fortsetzung folgt …</i></p>"}]'::jsonb, 'a0000000-0000-0000-0000-000000000002'),
    ('5d8487bc-a332-5cdd-bf48-20905070200f', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 1, 'draht', 'Expeditionsprotokoll 02: Das Schiff nimmt Form an', '[{"type": "text", "html": "<ul><li><b>Standort:</b> Werft hinter dem Lagerhaus</li><li><b>Wetter:</b> bewölkt, am Abend Regen</li></ul><h3>Logbuch-Eintrag:</h3><p>Am Morgen haben die Crews mit dem Pionierbau begonnen: Der Rumpf des Piratenschiffs steht schon.</p><p><b>Am Nachmittag gewann die Crew «Sturmvogel» die Seeräuber-Olympiade knapp vor den «Haien».</b></p>"}]'::jsonb, 'a0000000-0000-0000-0000-000000000003'),
    ('c45f6dcd-a6b8-5a1b-8b18-e0140dc7e860', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '80dcdf30-eaad-56b6-82a7-4e624b207eba', 1, 'instagram', '', '[{"type": "paragraph", "text": "Tag 2 im Sommerlager: Das Piratenschiff nimmt Form an ⚓🏴‍☠️\n\nMorgen geht die Seeräuber-Olympiade weiter!\n\n#pfadi #sommerlager #piraten"}]'::jsonb, 'a0000000-0000-0000-0000-000000000003')
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_material_items (id, camp_id, list_id, activity_id, period_id, article, quantity, unit, done) VALUES
    ('dfed06f9-36f5-5a44-946f-8ab8b9a5bf90', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', NULL, '80dcdf30-eaad-56b6-82a7-4e624b207eba', 'Apotheke', 1, 'Koffer', true),
    ('4d91cebf-4b36-558f-8ccb-1320fe28f1e5', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', NULL, '80dcdf30-eaad-56b6-82a7-4e624b207eba', 'Blachen', 8, 'Stk', false),
    ('95248442-37ca-52db-8c00-869047e7637d', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', 'dce9196c-70a1-50b1-b7ab-66c43f78c369', NULL, '80dcdf30-eaad-56b6-82a7-4e624b207eba', 'Spielkiste', 1, 'Stk', false),
    ('a873982e-4035-578b-8f20-9e074e0331d8', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '69d7b577-e115-5dc0-a97e-78b951259385', NULL, '80dcdf30-eaad-56b6-82a7-4e624b207eba', 'Teigwaren', 6, 'kg', false),
    ('ecd9a3e2-e33f-5365-812e-e5b23653ed9f', '406c0cbe-be8c-5bb7-9e71-f0a36752d2da', '69d7b577-e115-5dc0-a97e-78b951259385', NULL, '80dcdf30-eaad-56b6-82a7-4e624b207eba', 'Äpfel', 5, 'kg', false)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camps (id, title, short_title, motto, department, address_name, address_street, address_zipcode, address_city, created_by) VALUES
    ('c49b5e6a-4564-5f77-a032-e936bf024057', 'Wolfslager – Dschungel', 'Wolfslager', 'Im Dschungel', 'Wölfe', 'Pfadiheim Waldhütte', 'Waldweg 3', '8000', 'Zürich', 'a0000000-0000-0000-0000-000000000004')
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_members (camp_id, user_id, role) VALUES
    ('c49b5e6a-4564-5f77-a032-e936bf024057', 'a0000000-0000-0000-0000-000000000004', 'manager'),
    ('c49b5e6a-4564-5f77-a032-e936bf024057', 'a0000000-0000-0000-0000-000000000006', 'member'),
    ('c49b5e6a-4564-5f77-a032-e936bf024057', 'a0000000-0000-0000-0000-000000000001', 'manager')
ON CONFLICT DO NOTHING;

INSERT INTO camp_periods (id, camp_id, description, start_date, end_date) VALUES
    ('2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'Hauptlager', CURRENT_DATE + 60, CURRENT_DATE + 62)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_categories (id, camp_id, short, name, color, numbering_style, position) VALUES
    ('95689144-a0e3-5ad7-837b-5ef0e1799497', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'ES', 'Essen', '#bdbdbd', '-', 0),
    ('b3265291-eb9d-5a5a-b6d3-b53a1f23f1f5', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'LA', 'Lageraktivität', '#ff9800', 'A', 1),
    ('a2b8b110-82e9-5b09-b2cf-a980af7c6a16', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'LP', 'Lagerprogramm', '#90b7e4', '1', 2),
    ('e63b70b1-0d7f-586b-8357-d8cce79b31b8', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'LS', 'Lagersport', '#4caf50', '1', 3)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_progress_labels (id, camp_id, title, position) VALUES
    ('268572b7-672f-5c23-86a5-d9f67ff78b70', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'In Planung', 0),
    ('b06c394c-1840-534b-8704-cc6941cd87a3', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'Geplant', 1),
    ('bee19e82-013a-5bb2-881c-2724fdb8986b', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'Lagerleitung OK', 2)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_material_lists (id, camp_id, name) VALUES
    ('771a0218-06f4-5d8d-a952-3a6543d1e2ce', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'Packliste'),
    ('0f20d495-93a6-5ab8-b40f-e24ec75fe196', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'Einkauf')
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_activities (id, camp_id, category_id, progress_label_id, title, location, story, safety, notes, storyboard) VALUES
    ('a3816149-05a9-592b-831f-1e308496412c', 'c49b5e6a-4564-5f77-a032-e936bf024057', '95689144-a0e3-5ad7-837b-5ef0e1799497', 'bee19e82-013a-5bb2-881c-2724fdb8986b', 'Zmorge', '', '', '', '', '[]'::jsonb),
    ('0c451880-3798-5bfb-9f2e-42cf142ab2ee', 'c49b5e6a-4564-5f77-a032-e936bf024057', '95689144-a0e3-5ad7-837b-5ef0e1799497', 'bee19e82-013a-5bb2-881c-2724fdb8986b', 'Zmittag', '', '', '', '', '[]'::jsonb),
    ('8907ee90-24a3-512c-8e8b-9507b865b9b5', 'c49b5e6a-4564-5f77-a032-e936bf024057', '95689144-a0e3-5ad7-837b-5ef0e1799497', 'bee19e82-013a-5bb2-881c-2724fdb8986b', 'Znacht', '', '', '', '', '[]'::jsonb),
    ('ba49a723-fa05-5ed2-9516-bdb8603d46b0', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'a2b8b110-82e9-5b09-b2cf-a980af7c6a16', 'b06c394c-1840-534b-8704-cc6941cd87a3', 'Ankunft im Dschungel', '', '', '', '', '[]'::jsonb),
    ('d534a077-d3e2-55d9-8dd8-b699bb023bf3', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'b3265291-eb9d-5a5a-b6d3-b53a1f23f1f5', 'b06c394c-1840-534b-8704-cc6941cd87a3', 'Balus Spielnachmittag', '', '', '', '', '[]'::jsonb),
    ('0dafdb98-1a4b-5766-8b88-004afe541328', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'e63b70b1-0d7f-586b-8357-d8cce79b31b8', '268572b7-672f-5c23-86a5-d9f67ff78b70', 'Wolfsjagd', '', '', '', '', '[]'::jsonb),
    ('68e4ea58-e64d-5cce-9aa2-b338c0733426', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'a2b8b110-82e9-5b09-b2cf-a980af7c6a16', '268572b7-672f-5c23-86a5-d9f67ff78b70', 'Geschichte am Feuer', '', '', '', '', '[]'::jsonb),
    ('8010033a-9845-5cd9-a269-f1b92f2aba2c', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'a2b8b110-82e9-5b09-b2cf-a980af7c6a16', 'b06c394c-1840-534b-8704-cc6941cd87a3', 'Aufräumen und Abschluss', '', '', '', '', '[]'::jsonb)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_schedule_entries (id, camp_id, activity_id, period_id, start_offset, end_offset) VALUES
    ('d6557f59-ee97-5c96-a0c1-9b38b541b9a7', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'a3816149-05a9-592b-831f-1e308496412c', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 1920, 1965),
    ('b231a15f-3177-5dbb-bc44-1c033b75d7b5', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'a3816149-05a9-592b-831f-1e308496412c', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 3360, 3405),
    ('caac8bf4-99ec-5b67-8fe6-19abf797162f', 'c49b5e6a-4564-5f77-a032-e936bf024057', '0c451880-3798-5bfb-9f2e-42cf142ab2ee', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 720, 780),
    ('c3382da2-be8e-58a9-8362-cbc45a3ec435', 'c49b5e6a-4564-5f77-a032-e936bf024057', '0c451880-3798-5bfb-9f2e-42cf142ab2ee', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 2160, 2220),
    ('a2e9716b-a56e-5067-97f5-cc7f72441e88', 'c49b5e6a-4564-5f77-a032-e936bf024057', '0c451880-3798-5bfb-9f2e-42cf142ab2ee', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 3600, 3660),
    ('95aa6580-5c34-5ac4-81a4-6e674de5bb86', 'c49b5e6a-4564-5f77-a032-e936bf024057', '8907ee90-24a3-512c-8e8b-9507b865b9b5', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 1080, 1140),
    ('e9147cfd-32b0-5418-b3af-c04204032aa3', 'c49b5e6a-4564-5f77-a032-e936bf024057', '8907ee90-24a3-512c-8e8b-9507b865b9b5', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 2520, 2580),
    ('76c32554-09f2-52fe-80e7-15521f3bb5df', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'ba49a723-fa05-5ed2-9516-bdb8603d46b0', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 570, 690),
    ('d76cd0c9-4633-5842-afd6-d41c8b136058', 'c49b5e6a-4564-5f77-a032-e936bf024057', 'd534a077-d3e2-55d9-8dd8-b699bb023bf3', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 840, 1020),
    ('62a8f3fa-b4cc-572a-ba23-a925c393b44d', 'c49b5e6a-4564-5f77-a032-e936bf024057', '0dafdb98-1a4b-5766-8b88-004afe541328', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 1980, 2145),
    ('060f457f-2cf7-5e45-a761-68b0202d1c94', 'c49b5e6a-4564-5f77-a032-e936bf024057', '68e4ea58-e64d-5cce-9aa2-b338c0733426', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 1170, 1230),
    ('c09df1e6-ccbc-50d4-aeb1-3fae2902348b', 'c49b5e6a-4564-5f77-a032-e936bf024057', '68e4ea58-e64d-5cce-9aa2-b338c0733426', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 2610, 2670),
    ('56118eb8-c17a-5a54-9f8d-3821217b79ab', 'c49b5e6a-4564-5f77-a032-e936bf024057', '8010033a-9845-5cd9-a269-f1b92f2aba2c', '2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 3690, 3810)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_activity_responsibles (activity_id, user_id) VALUES
    ('ba49a723-fa05-5ed2-9516-bdb8603d46b0', 'a0000000-0000-0000-0000-000000000004'),
    ('d534a077-d3e2-55d9-8dd8-b699bb023bf3', 'a0000000-0000-0000-0000-000000000006'),
    ('0dafdb98-1a4b-5766-8b88-004afe541328', 'a0000000-0000-0000-0000-000000000004'),
    ('68e4ea58-e64d-5cce-9aa2-b338c0733426', 'a0000000-0000-0000-0000-000000000006'),
    ('8010033a-9845-5cd9-a269-f1b92f2aba2c', 'a0000000-0000-0000-0000-000000000004'),
    ('8010033a-9845-5cd9-a269-f1b92f2aba2c', 'a0000000-0000-0000-0000-000000000006')
ON CONFLICT DO NOTHING;

INSERT INTO camp_material_items (id, camp_id, list_id, activity_id, period_id, article, quantity, unit, done) VALUES
    ('b368e8d4-68f9-5d36-81f8-3f64a463fbcd', 'c49b5e6a-4564-5f77-a032-e936bf024057', '771a0218-06f4-5d8d-a952-3a6543d1e2ce', 'd534a077-d3e2-55d9-8dd8-b699bb023bf3', NULL, 'Tücher', 10, 'Stk', false)
ON CONFLICT (id) DO NOTHING;

INSERT INTO camp_day_responsibles (period_id, day_offset, user_id) VALUES
    ('2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 0, 'a0000000-0000-0000-0000-000000000004'),
    ('2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 1, 'a0000000-0000-0000-0000-000000000006'),
    ('2fb414bf-d5ff-5a4b-9420-fb79d9de890e', 2, 'a0000000-0000-0000-0000-000000000004')
ON CONFLICT DO NOTHING;
