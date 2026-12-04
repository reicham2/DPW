import assert from 'node:assert/strict';
import { test } from 'node:test';

// Regression tests for role-permission enforcement. Uses the users from db/seed.sql:
// admin (Leiter), Stufenleiter (Pfadi), Leiter Eins (Pfadi), Leiter Zwei (Wölfe), Pio Eins (Pio).
const baseUrl = (process.env.DPW_API_BASE_URL || 'http://127.0.0.1:8000/api').replace(/\/+$/, '');
const ids = {
	admin: 'a0000000-0000-0000-0000-000000000001',
	stufenleiter: 'a0000000-0000-0000-0000-000000000002',
	leiterPfadi: 'a0000000-0000-0000-0000-000000000003',
	leiterWoelfe: 'a0000000-0000-0000-0000-000000000004',
	pio: 'a0000000-0000-0000-0000-000000000005',
};
const pfadiActivity = 'b0000000-0000-0000-0000-000000000002';
const pioActivity = 'b0000000-0000-0000-0000-000000000004';
const sharedActivity = 'b0000000-0000-0000-0000-000000000012'; // Pfadi, Leiter Zwei responsible
const woelfeFormActivity = 'b0000000-0000-0000-0000-000000000016';

async function call(user, method, path, body) {
	const headers = { Authorization: `Bearer debug:${ids[user]}` };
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
		// Some endpoints answer with an empty body.
	}
	return { status: res.status, text, json };
}

function expectStatus(result, status) {
	assert.equal(result.status, status, result.text);
	return result.json;
}

async function getUser(id) {
	const users = expectStatus(await call('admin', 'GET', '/users'), 200);
	return users.find((u) => u.id === id);
}

test('user management never lets a role manage admins, peers or other Stufen', async () => {
	const leiter = await getUser(ids.leiterPfadi);
	try {
		// Make a Pfadi admin, then let the Pfadi Stufenleiter try to demote or delete them.
		expectStatus(await call('admin', 'PATCH', `/admin/users/${ids.leiterPfadi}`,
			{ display_name: leiter.display_name, department: 'Pfadi', role: 'admin' }), 200);
		expectStatus(await call('stufenleiter', 'PATCH', `/admin/users/${ids.leiterPfadi}`,
			{ display_name: leiter.display_name, department: 'Pfadi', role: 'Leiter' }), 403);
		expectStatus(await call('stufenleiter', 'DELETE', `/admin/users/${ids.leiterPfadi}`), 403);
		assert.equal((await getUser(ids.leiterPfadi)).role, 'admin');
	} finally {
		expectStatus(await call('admin', 'PATCH', `/admin/users/${ids.leiterPfadi}`,
			{ display_name: leiter.display_name, department: 'Pfadi', role: 'Leiter' }), 200);
	}

	const self = await getUser(ids.stufenleiter);
	expectStatus(await call('stufenleiter', 'PATCH', `/admin/users/${ids.stufenleiter}`,
		{ display_name: self.display_name, department: 'Wölfe', role: self.role }), 403);
	expectStatus(await call('stufenleiter', 'PATCH', `/admin/users/${ids.leiterPfadi}`,
		{ display_name: leiter.display_name, department: 'Wölfe', role: 'Leiter' }), 403);

	// A request without a role keeps the current role instead of demoting to Mitglied.
	const kept = expectStatus(await call('stufenleiter', 'PATCH', `/admin/users/${ids.leiterPfadi}`,
		{ display_name: leiter.display_name }), 200);
	assert.equal(kept.role, 'Leiter');
	assert.equal(kept.department, 'Pfadi');
});

test('saving role permissions stores every field as sent', async () => {
	const all = expectStatus(await call('admin', 'GET', '/admin/role-permissions'), 200);
	const original = all.find((p) => p.role === 'Leiter');
	assert.ok(original, 'seeded Leiter role');
	const changed = {
		...original,
		materials_manage_scope: 'none',
		ideenkiste_scope: 'own_dept',
		ideenkiste_add_scope: 'all',
		ideenkiste_delete_scope: 'own_dept',
	};
	try {
		expectStatus(await call('admin', 'PUT', '/admin/role-permissions', changed), 200);
		const saved = expectStatus(await call('admin', 'GET', '/admin/role-permissions'), 200)
			.find((p) => p.role === 'Leiter');
		for (const key of ['materials_manage_scope', 'ideenkiste_scope', 'ideenkiste_add_scope', 'ideenkiste_delete_scope'])
			assert.equal(saved[key], changed[key], key);
		expectStatus(await call('admin', 'PUT', '/admin/role-permissions',
			{ ...original, materials_manage_scope: 'own_dept' }), 400);
	} finally {
		expectStatus(await call('admin', 'PUT', '/admin/role-permissions', original), 200);
	}
});

test('admin can always manage materials and locations', async () => {
	expectStatus(await call('admin', 'GET', '/admin/materials'), 200);
	expectStatus(await call('admin', 'GET', '/admin/locations'), 200);
	expectStatus(await call('leiterPfadi', 'GET', '/admin/materials'), 403);
});

test('mail and form drafts require rights for that activity', async () => {
	expectStatus(await call('admin', 'PUT', `/activities/${pfadiActivity}/mail-draft`,
		{ subject: 'Elternbrief', body_html: '<p>x</p>', recipients: ['eltern@example.invalid'], cc: [] }), 200);
	try {
		expectStatus(await call('leiterWoelfe', 'GET', `/activities/${pfadiActivity}/mail-draft`), 403);
		expectStatus(await call('leiterWoelfe', 'PUT', `/activities/${pfadiActivity}/mail-draft`,
			{ subject: 'x', recipients: ['other@example.invalid'] }), 403);
		expectStatus(await call('leiterWoelfe', 'DELETE', `/activities/${pfadiActivity}/mail-draft`), 403);
		const draft = expectStatus(await call('leiterPfadi', 'GET', `/activities/${pfadiActivity}/mail-draft`), 200);
		assert.deepEqual(draft.recipients, ['eltern@example.invalid']);
	} finally {
		expectStatus(await call('admin', 'DELETE', `/activities/${pfadiActivity}/mail-draft`), 200);
	}

	expectStatus(await call('pio', 'PUT', `/activities/${pfadiActivity}/form-draft`, { questions: [] }), 403);
	expectStatus(await call('leiterWoelfe', 'GET', `/activities/${pfadiActivity}/form-draft`), 403);
	expectStatus(await call('leiterWoelfe', 'DELETE', `/activities/${pfadiActivity}/form-draft`), 403);
});

test('form answers stay with form rights and response ids are bound to their activity', async () => {
	const readerStats = expectStatus(await call('leiterPfadi', 'GET', `/activities/${pfadiActivity}/form/stats`), 200);
	assert.equal(readerStats.exists, true);
	assert.deepEqual(readerStats.stats.questions, {});
	const adminStats = expectStatus(await call('admin', 'GET', `/activities/${pfadiActivity}/form/stats`), 200);
	assert.ok(Object.keys(adminStats.stats.questions).length > 0);

	const responses = expectStatus(await call('admin', 'GET', `/activities/${woelfeFormActivity}/form/responses`), 200);
	const list = Array.isArray(responses) ? responses : responses.responses;
	assert.ok(list.length > 0, 'seeded Wölfe responses');
	const foreignId = list[0].id;
	expectStatus(await call('admin', 'GET', `/activities/${pfadiActivity}/form/responses/${foreignId}`), 404);
	expectStatus(await call('admin', 'DELETE', `/activities/${pfadiActivity}/form/responses/${foreignId}`), 404);
	expectStatus(await call('admin', 'GET', `/activities/${woelfeFormActivity}/form/responses/${foreignId}`), 200);
});

test('responsible leaders see activities of other Stufen; revoking a share link needs edit rights', async () => {
	expectStatus(await call('leiterWoelfe', 'GET', `/activities/${sharedActivity}`), 200);
	const list = expectStatus(await call('leiterWoelfe', 'GET', '/activities'), 200);
	assert.ok(list.some((a) => a.id === sharedActivity));

	expectStatus(await call('pio', 'GET', `/activities/${pioActivity}`), 200);
	expectStatus(await call('pio', 'DELETE', `/activities/${pioActivity}/share`), 403);
});
