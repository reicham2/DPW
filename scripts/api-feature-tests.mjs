import assert from 'node:assert/strict';
import { test } from 'node:test';

const baseUrl = (process.env.DPW_API_BASE_URL || 'http://127.0.0.1:8000/api').replace(/\/+$/, '');
const adminToken = 'debug:a0000000-0000-0000-0000-000000000001';
const memberToken = 'debug:a0000000-0000-0000-0000-000000000002';
const allOn = {
	mail: true,
	notification_mail: true,
	forms: true,
	idea_box: true,
	event_publication: true,
	sharing: true,
	camp: true,
};

async function request(method, path, token, body) {
	const headers = {};
	if (token) headers.Authorization = `Bearer ${token}`;
	if (body !== undefined) headers['Content-Type'] = 'application/json';
	const response = await fetch(`${baseUrl}${path}`, {
		method, headers,
		body: body === undefined ? undefined : JSON.stringify(body),
		signal: AbortSignal.timeout(10000),
	});
	const text = await response.text();
	let json = null;
	try { json = JSON.parse(text); } catch { /* not JSON */ }
	return { status: response.status, text, json };
}

function expectStatus(response, expected) {
	assert.equal(response.status, expected, response.text);
	return response.json;
}

function expectDisabled(response) {
	assert.equal(expectStatus(response, 403).error, 'Diese Funktion wurde von den Admins deaktiviert.');
}

test('admins switch features on and off; disabled features are rejected centrally and broadcast live', async () => {
	const socketUrl = new URL(baseUrl);
	socketUrl.protocol = socketUrl.protocol === 'https:' ? 'wss:' : 'ws:';
	socketUrl.pathname = `${socketUrl.pathname.replace(/\/api$/, '').replace(/\/+$/, '')}/ws`;
	socketUrl.search = new URLSearchParams({ token: memberToken }).toString();
	const messages = [];
	let socket;

	try {
		assert.deepEqual(expectStatus(await request('PUT', '/admin/features', adminToken, allOn), 200), allOn);
		assert.deepEqual(expectStatus(await request('GET', '/setup/auth-config'), 200).features, allOn);

		// Only system administrators may switch features; input is validated.
		expectStatus(await request('PUT', '/admin/features', memberToken, { mail: false }), 403);
		expectStatus(await request('PUT', '/admin/features', adminToken, { nope: false }), 400);
		expectStatus(await request('PUT', '/admin/features', adminToken, { mail: 'false' }), 400);
		expectStatus(await request('PUT', '/admin/features', adminToken, {}), 400);
		expectStatus(await request('PUT', '/admin/features', adminToken, { notification_mail: 'admin' }), 400);

		// Admin-only: system administrators keep the feature, everyone else gets 403.
		assert.equal(expectStatus(await request('PUT', '/admin/features', adminToken, { camp: 'admin' }), 200).camp, 'admin');
		assert.equal(expectStatus(await request('GET', '/setup/auth-config'), 200).features.camp, 'admin');
		expectStatus(await request('GET', '/camps', adminToken), 200);
		assert.equal(expectStatus(await request('GET', '/camps', memberToken), 403).error, 'Diese Funktion ist nur für Admins freigegeben.');
		expectStatus(await request('GET', '/camps'), 401);
		expectStatus(await request('PUT', '/admin/features', adminToken, { camp: true }), 200);
		expectStatus(await request('GET', '/camps', memberToken), 200);

		expectStatus(await request('GET', '/ideaBox', memberToken), 200);
		expectStatus(await request('GET', '/mail-templates', adminToken), 200);

		socket = new WebSocket(socketUrl);
		socket.addEventListener('message', (event) => messages.push(JSON.parse(String(event.data))));
		await new Promise((resolve, reject) => {
			const timeout = setTimeout(() => reject(new Error('WebSocket connection timed out')), 5000);
			socket.addEventListener('open', () => { clearTimeout(timeout); resolve(); }, { once: true });
		});

		const saved = expectStatus(await request('PUT', '/admin/features', adminToken, {
			idea_box: false, mail: false, forms: false, sharing: false, event_publication: false, camp: false,
		}), 200);
		assert.deepEqual(saved, { ...allOn, idea_box: false, mail: false, forms: false, sharing: false, event_publication: false, camp: false });
		assert.equal(expectStatus(await request('GET', '/setup/auth-config'), 200).features.idea_box, false);

		const deadline = Date.now() + 5000;
		let update;
		while (!update && Date.now() < deadline) {
			update = messages.find((m) => m.event === 'features_updated');
			if (!update) await new Promise((resolve) => setTimeout(resolve, 20));
		}
		assert.ok(update, 'features_updated was not broadcast');
		assert.equal(update.features.idea_box, false);

		// Reads, writes and public pages of switched-off features answer 403, even for admins.
		expectDisabled(await request('GET', '/ideaBox', memberToken));
		expectDisabled(await request('POST', '/ideaBox', adminToken, { title: 'x' }));
		expectDisabled(await request('GET', '/mail-templates', adminToken));
		expectDisabled(await request('POST', '/send-mail', adminToken, {}));
		expectDisabled(await request('GET', '/form-templates', adminToken));
		expectDisabled(await request('GET', '/forms/does-not-exist'));
		expectDisabled(await request('GET', '/shared/does-not-exist'));
		expectDisabled(await request('GET', '/event-templates', adminToken));
		expectDisabled(await request('GET', '/camps', memberToken));
		expectDisabled(await request('POST', '/camps', adminToken, { title: 'x' }));

		// Core features keep working.
		expectStatus(await request('GET', '/activities', memberToken), 200);
		expectStatus(await request('GET', '/me', memberToken), 200);

		expectStatus(await request('PUT', '/admin/features', adminToken, { idea_box: true }), 200);
		expectStatus(await request('GET', '/ideaBox', memberToken), 200);
	} finally {
		socket?.close();
		await request('PUT', '/admin/features', adminToken, allOn);
	}
});
