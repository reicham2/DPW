import assert from 'node:assert/strict';
import { test } from 'node:test';

// Exercises the admin Excel import API against a seeded development stack
// (db/seed.sql maps Pfadi to P/PI, Wölfe to W and Biber to B).
const baseUrl = (process.env.DPW_API_BASE_URL || 'http://127.0.0.1:8000/api').replace(/\/+$/, '');
const adminToken = 'debug:a0000000-0000-0000-0000-000000000001';
const deniedToken = 'debug:f0000000-0000-0000-0000-000000000001';

async function call(method, path, { token = adminToken, body } = {}) {
	const headers = { Authorization: `Bearer ${token}` };
	if (body !== undefined) headers['Content-Type'] = 'application/json';
	const res = await fetch(`${baseUrl}${path}`, {
		method,
		headers,
		body: body === undefined ? undefined : JSON.stringify(body),
		signal: AbortSignal.timeout(20000),
	});
	const text = await res.text();
	let json = null;
	try {
		json = text ? JSON.parse(text) : null;
	} catch {
		// Non-JSON bodies are reported through `text`.
	}
	return { status: res.status, text, json };
}

function expectStatus(result, status) {
	assert.equal(result.status, status, result.text);
	return result.json;
}

const marker = `Importtest ${Date.now()}`;
const items = [
	{ title: `${marker} Aktivität`, date: '2031-01-11', start_time: '13:00', end_time: '16:00', department: 'Pfadi' },
	{ title: `${marker} Aktivität`, date: '2031-01-11', start_time: '13:00', end_time: '16:00', department: 'Wölfe' },
	{ title: `${marker} Plauschabend`, date: '2031-02-13', start_time: '18:00', end_time: '21:00', department: 'Biber' },
];

test('import endpoints require system administration rights', async () => {
	expectStatus(await call('GET', '/admin/activity-import/config', { token: deniedToken }), 403);
	expectStatus(await call('POST', '/admin/activity-import', { token: deniedToken, body: { items } }), 403);
	expectStatus(await call('GET', '/admin/activity-import/batches', { token: deniedToken }), 403);
});

test('import settings are seeded, validated and saved', async () => {
	const config = expectStatus(await call('GET', '/admin/activity-import/config'), 200);
	assert.deepEqual(config.types.map((t) => [t.name, t.pattern, t.start_time, t.end_time]), [
		['Schnuppertag', 'Schnupper', '13:00', '16:00'],
		['Plauschabig', 'Plauschabend', '18:00', '21:00'],
		['Aktivität', 'Aktivität', '13:00', '16:00'],
	]);
	assert.equal(config.legend.length, 15);
	assert.deepEqual([...config.departments.find((d) => d.department === 'Pfadi').codes].sort(), ['P', 'PI']);

	const invalid = structuredClone({ legend: config.legend, types: config.types, departments: config.departments });
	invalid.departments.push({ department: 'Leiter', codes: ['XYZ'] });
	assert.match(expectStatus(await call('PUT', '/admin/activity-import/config', { body: invalid }), 400).error, /Legende/);

	const settings = { legend: config.legend, types: config.types, departments: config.departments };
	const saved = expectStatus(await call('PUT', '/admin/activity-import/config', { body: settings }), 200);
	assert.deepEqual(saved, settings);
	assert.equal(typeof config.wp_configured, 'boolean');
	assert.ok(Array.isArray(config.default_event_template_departments));
});

test('a Stufe can have its own import types', async () => {
	const config = expectStatus(await call('GET', '/admin/activity-import/config'), 200);
	const original = { legend: config.legend, types: config.types, departments: config.departments };
	assert.ok(config.departments.every((d) => d.types === null), 'Stufen start with the default types');

	const own = structuredClone(original);
	own.departments.find((d) => d.department === 'Pfadi').types = [
		{ name: 'Pfadi-Aktivität', pattern: 'Aktivität', start_time: '14:00', end_time: '17:00', enabled: true },
	];
	try {
		const saved = expectStatus(await call('PUT', '/admin/activity-import/config', { body: own }), 200);
		assert.deepEqual(saved.departments.find((d) => d.department === 'Pfadi').types, own.departments.find((d) => d.department === 'Pfadi').types);
		assert.deepEqual(saved.types, original.types);
		const reloaded = expectStatus(await call('GET', '/admin/activity-import/config'), 200);
		assert.equal(reloaded.departments.find((d) => d.department === 'Pfadi').types[0].start_time, '14:00');
		assert.ok(reloaded.departments.filter((d) => d.department !== 'Pfadi').every((d) => d.types === null));

		const empty = structuredClone(original);
		empty.departments.find((d) => d.department === 'Pfadi').types = [];
		assert.match(expectStatus(await call('PUT', '/admin/activity-import/config', { body: empty }), 400).error, /Pfadi/);
	} finally {
		expectStatus(await call('PUT', '/admin/activity-import/config', { body: original }), 200);
	}
});

test('preview, import, duplicate protection and complete undo', async () => {
	let preview = expectStatus(await call('POST', '/admin/activity-import/preview', { body: { items } }), 200);
	assert.deepEqual(preview.items.map((i) => i.duplicate), [false, false, false]);

	expectStatus(
		await call('POST', '/admin/activity-import', { body: { items: [{ ...items[0], date: '2031-02-30' }] } }),
		400,
	);

	const created = expectStatus(
		await call('POST', '/admin/activity-import', { body: { file_name: '2031_Daten.xlsm', items: [...items, items[0]] } }),
		201,
	);
	assert.equal(created.created_count, 3);
	assert.equal(created.skipped_count, 0);
	assert.equal(created.undo_days, 14);

	const activities = expectStatus(await call('GET', '/activities'), 200).filter((a) => a.title.startsWith(marker));
	assert.equal(activities.length, 3);
	const biber = activities.find((a) => a.department === 'Biber');
	assert.deepEqual([biber.date, biber.start_time, biber.end_time, biber.goal, biber.location], ['2031-02-13', '18:00', '21:00', '', '']);

	preview = expectStatus(await call('POST', '/admin/activity-import/preview', { body: { items } }), 200);
	assert.deepEqual(preview.items.map((i) => i.duplicate), [true, true, true]);
	const again = expectStatus(await call('POST', '/admin/activity-import', { body: { items } }), 201);
	assert.equal(again.created_count, 0);
	assert.equal(again.skipped_count, 3);

	const { batches } = expectStatus(await call('GET', '/admin/activity-import/batches'), 200);
	const batch = batches.find((b) => b.id === created.batch_id);
	assert.equal(batch.file_name, '2031_Daten.xlsm');
	assert.equal(batch.activity_count, 3);
	assert.equal(batch.remaining_count, 3);
	assert.equal(batch.can_undo, true);

	expectStatus(await call('POST', `/admin/activity-import/batches/${created.batch_id}/undo`, { token: deniedToken }), 403);
	const undone = expectStatus(await call('POST', `/admin/activity-import/batches/${created.batch_id}/undo`), 200);
	assert.equal(undone.deleted_count, 3);
	const remaining = expectStatus(await call('GET', '/activities'), 200).filter((a) => a.title.startsWith(marker));
	assert.equal(remaining.length, 0);
	expectStatus(await call('POST', `/admin/activity-import/batches/${created.batch_id}/undo`), 409);
	expectStatus(await call('POST', '/admin/activity-import/batches/not-a-uuid/undo'), 404);

	const after = expectStatus(await call('GET', '/admin/activity-import/batches'), 200).batches.find((b) => b.id === created.batch_id);
	assert.equal(after.can_undo, false);
	assert.equal(after.undone_count, 3);
	assert.equal(after.remaining_count, 0);
});

// Needs a stack whose WordPress connection points at a test double (DPW_ACTIVITY_IMPORT_WP_TESTS=1);
// otherwise only the "not configured" refusal is checked.
const wpTests = process.env.DPW_ACTIVITY_IMPORT_WP_TESTS === '1';

async function waitForBatch(batchId, done) {
	for (let attempt = 0; attempt < 100; attempt++) {
		const { batches } = expectStatus(await call('GET', '/admin/activity-import/batches'), 200);
		const batch = batches.find((b) => b.id === batchId);
		if (done(batch)) return batch;
		await new Promise((resolve) => setTimeout(resolve, 200));
	}
	throw new Error(`batch ${batchId} did not reach the expected state`);
}

test('imported activities can be published as Events and are removed from the website on undo', async (t) => {
	const config = expectStatus(await call('GET', '/admin/activity-import/config'), 200);
	const eventItems = items.map((item) => ({ ...item, title: item.title.replace(marker, `${marker} Event`) }));
	if (!config.wp_configured || !wpTests) {
		if (!config.wp_configured) {
			const refused = expectStatus(
				await call('POST', '/admin/activity-import', { body: { items: eventItems, publish_events: true } }),
				400,
			);
			assert.match(refused.error, /WordPress/);
		}
		t.skip('WordPress test double not configured');
		return;
	}
	assert.ok(config.default_event_template_departments.includes('Pfadi'));

	const created = expectStatus(
		await call('POST', '/admin/activity-import', { body: { file_name: 'events.xlsm', items: eventItems, publish_events: true } }),
		201,
	);
	assert.equal(created.publish_events, true);
	const published = await waitForBatch(created.batch_id, (b) => !b.website_sync_running && b.published_count === 3);
	assert.equal(published.publication_count, 3);
	assert.equal(published.publish_events, true);

	const pfadi = expectStatus(await call('GET', '/activities'), 200).find(
		(a) => a.title === eventItems[0].title && a.department === 'Pfadi',
	);
	const publication = expectStatus(await call('GET', `/activities/${pfadi.id}/event-publication`), 200);
	assert.equal(publication.title, `Pfadi: ${eventItems[0].title}`);
	assert.match(publication.body_html, /13:00/);
	assert.ok(publication.wp_event_id);

	const undone = expectStatus(await call('POST', `/admin/activity-import/batches/${created.batch_id}/undo`), 200);
	assert.equal(undone.deleted_count, 3);
	assert.equal(undone.website_events_to_remove, 3);
	const cleaned = await waitForBatch(created.batch_id, (b) => !b.website_sync_running && b.pending_website_deletions === 0);
	assert.equal(cleaned.publication_count, 0);

	expectStatus(await call('POST', `/admin/activity-import/batches/${created.batch_id}/website-sync`), 200);
	expectStatus(await call('POST', '/admin/activity-import/batches/00000000-0000-0000-0000-000000000000/website-sync'), 404);
});
