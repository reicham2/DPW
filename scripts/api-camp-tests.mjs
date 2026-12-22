import assert from 'node:assert/strict';
import { after, before, test } from 'node:test';

// Camp planning API: per-camp roles, validation and team rules.
// Uses the users from db/seed.sql: Stufenleiter (Pfadi), Leiter Eins (Pfadi), Leiter Zwei (Wölfe).
const baseUrl = (process.env.DPW_API_BASE_URL || 'http://127.0.0.1:8000/api').replace(/\/+$/, '');
const ids = {
	admin: 'a0000000-0000-0000-0000-000000000001',
	stufenleiter: 'a0000000-0000-0000-0000-000000000002',
	leiterPfadi: 'a0000000-0000-0000-0000-000000000003',
	leiterWoelfe: 'a0000000-0000-0000-0000-000000000004',
};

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
		// 204 responses have no body.
	}
	return { status: res.status, text, json };
}

function expectStatus(result, status) {
	assert.equal(result.status, status, result.text);
	return result.json;
}

// The camp feature defaults to «Nur Admins»; these tests need it for everyone.
let previousCampMode;
before(async () => {
	previousCampMode = expectStatus(await call('admin', 'GET', '/setup/auth-config'), 200).features.camp;
	expectStatus(await call('admin', 'PUT', '/admin/features', { camp: true }), 200);
});
after(async () => {
	if (previousCampMode !== undefined) await call('admin', 'PUT', '/admin/features', { camp: previousCampMode });
});

test('camp roles, program, team and material', async () => {
	const full = expectStatus(await call('stufenleiter', 'POST', '/camps', {
		title: 'API-Testlager',
		department: 'Pfadi',
		period: { description: 'Hauptlager', start_date: '2030-07-06', end_date: '2030-07-12' },
	}), 201);
	const campId = full.camp.id;
	try {
		assert.equal(full.my_role, 'manager');
		assert.equal(full.categories.length, 4);
		const periodId = full.periods[0].id;
		const ls = full.categories.find((c) => c.short === 'LS').id;
		const list = full.material_lists[0].id;

		// Invalid input is rejected with German messages.
		const badPeriod = await call('stufenleiter', 'POST', '/camps', {
			title: 'x', period: { start_date: '2030-07-12', end_date: '2030-07-06' },
		});
		assert.equal(badPeriod.status, 400);
		assert.match(badPeriod.json.error, /Enddatum/);

		// Department members read as guests; other departments do not see the camp.
		assert.equal(expectStatus(await call('leiterPfadi', 'GET', `/camps/${campId}`), 200).my_role, 'guest');
		expectStatus(await call('leiterWoelfe', 'GET', `/camps/${campId}`), 404);
		expectStatus(await call('leiterPfadi', 'POST', `/camps/${campId}/activities`, {
			title: 'Gast', category_id: ls, period_id: periodId, start_offset: 480, end_offset: 540,
		}), 403);

		const activity = expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/activities`, {
			title: 'Morgefit', category_id: ls, period_id: periodId, start_offset: 1440 + 450, end_offset: 1440 + 480,
			responsible_ids: [ids.stufenleiter],
		}), 201);
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/activities`, {
			title: 'Zu spät', category_id: ls, period_id: periodId, start_offset: 7 * 1440, end_offset: 7 * 1440 + 60,
		}), 400);
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/schedule-entries/${activity.schedule_entry.id}`, {
			end_offset: 10,
		}), 400);

		// Lagerdraht: posts per day with content blocks and images; guests read them.
		const png = 'iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNkYAAAAAYAAjCB0C8AAAAASUVORK5CYII=';
		const post = expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 1, title: 'Tag 2',
			blocks: [{ type: 'heading', text: 'Logbuch' }, { type: 'paragraph', text: 'Heute haben wir **gebaut**.' }],
		}), 201);
		assert.equal(post.created_by, ids.stufenleiter);
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 99, title: 'Zu spät',
		}), 400);
		expectStatus(await call('leiterPfadi', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 0, title: 'Gast',
		}), 403);
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts/${post.id}/images`, {
			filename: 'kein-bild.png', content_type: 'image/png', data: 'aGFsbG8=',
		}), 400);
		const image = expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts/${post.id}/images`, {
			filename: 'bau.png', content_type: 'image/png', data: png,
		}), 201);
		const bytes = await fetch(`${baseUrl}/camps/${campId}/post-images/${image.id}`, {
			headers: { Authorization: `Bearer debug:${ids.leiterPfadi}` },
		});
		assert.equal(bytes.status, 200);
		assert.equal(bytes.headers.get('content-type'), 'image/png');
		const withPost = expectStatus(await call('leiterPfadi', 'GET', `/camps/${campId}`), 200);
		assert.equal(withPost.posts[0].images[0].id, image.id);
		assert.equal(withPost.posts[0].author_name.length > 0, true);
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/posts/${post.id}`, {
			blocks: [...post.blocks, { type: 'images', image_ids: [image.id] }],
		}), 200);
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/posts/${post.id}`, { blocks: [{ type: 'video' }] }), 400);
		assert.equal(expectStatus(await call('leiterPfadi', 'GET', `/camps/${campId}`), 200).posts[0].blocks[2].image_ids[0], image.id);
		expectStatus(await call('leiterPfadi', 'DELETE', `/camps/${campId}/post-images/${image.id}`), 403);
		expectStatus(await call('stufenleiter', 'DELETE', `/camps/${campId}/post-images/${image.id}`), 204);
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/posts/${post.id}`, { day_offset: 50 }), 400);
		// One Lagerdraht per day, any number of Instagram posts (caption + max. 10 images).
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 1, title: 'Noch ein Draht', blocks: [{ type: 'text', html: '<p>x</p>' }],
		}), 409);
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 1, kind: 'draht', title: ' ',
		}), 400);
		const insta = expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 1, kind: 'instagram', blocks: [{ type: 'paragraph', text: 'Baden 🏊 #pfadi' }],
		}), 201);
		assert.equal(insta.kind, 'instagram');
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 1, kind: 'instagram', blocks: [{ type: 'heading', text: 'x' }],
		}), 400);
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts`, {
			period_id: periodId, day_offset: 1, kind: 'instagram', blocks: [{ type: 'paragraph', text: 'x'.repeat(2201) }],
		}), 400);
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/posts/${insta.id}`, { kind: 'draht' }), 400);
		for (let i = 0; i < 10; i++) {
			expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts/${insta.id}/images`, {
				filename: `b${i}.png`, content_type: 'image/png', data: png,
			}), 201);
		}
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/posts/${insta.id}/images`, {
			filename: 'b11.png', content_type: 'image/png', data: png,
		}), 409);
		// Website (WordPress blog): only with DPW_CAMP_WP_TESTS=1 and a WordPress (or mock) behind the backend.
		if (process.env.DPW_CAMP_WP_TESTS === '1') {
			expectStatus(await call('stufenleiter', 'PUT', `/camps/${campId}/posts/${insta.id}/website`, {}), 400);
			expectStatus(await call('leiterPfadi', 'PUT', `/camps/${campId}/posts/${post.id}/website`, {}), 403);
			expectStatus(await call('stufenleiter', 'PUT', `/camps/${campId}/posts/${post.id}/website`, {}), 200);
			let published;
			for (let i = 0; i < 40 && published?.wp_status !== 'published'; i++) {
				await new Promise((r) => setTimeout(r, 250));
				published = expectStatus(await call('stufenleiter', 'GET', `/camps/${campId}`), 200).posts.find((p) => p.id === post.id);
				assert.notEqual(published.wp_status, 'failed', published.wp_error);
			}
			assert.equal(published.wp_status, 'published');
			assert.ok(published.wp_link);
			assert.equal(published.wp_publish_at, null);

			// Scheduled publication: WordPress publishes the post itself at publish_at.
			const website = `/camps/${campId}/posts/${post.id}/website`;
			expectStatus(await call('stufenleiter', 'PUT', website, { publish_at: 'morgen' }), 400);
			expectStatus(await call('stufenleiter', 'PUT', website, { publish_at: '2020-01-01T10:00:00Z' }), 400);
			const later = new Date(Date.now() + 3 * 86400000);
			later.setUTCSeconds(0, 0);
			const scheduled = expectStatus(await call('stufenleiter', 'PUT', website, { publish_at: later.toISOString() }), 200);
			assert.equal(new Date(scheduled.wp_publish_at).getTime(), later.getTime());
			// Updating without publish_at keeps the planned time; null publishes now.
			expectStatus(await call('stufenleiter', 'PUT', website, {}), 200);
			let current = expectStatus(await call('stufenleiter', 'GET', `/camps/${campId}`), 200).posts.find((p) => p.id === post.id);
			assert.equal(new Date(current.wp_publish_at).getTime(), later.getTime());
			const now = expectStatus(await call('stufenleiter', 'PUT', website, { publish_at: null }), 200);
			assert.ok(new Date(now.wp_publish_at).getTime() <= Date.now() + 1000);
			current = { wp_status: 'pending' };
			for (let i = 0; i < 40 && current.wp_status !== 'published'; i++) {
				await new Promise((r) => setTimeout(r, 250));
				current = expectStatus(await call('stufenleiter', 'GET', `/camps/${campId}`), 200).posts.find((p) => p.id === post.id);
			}
			assert.equal(current.wp_status, 'published', current.wp_error);
			expectStatus(await call('stufenleiter', 'DELETE', `/camps/${campId}/posts/${post.id}/website`), 204);
			current = expectStatus(await call('stufenleiter', 'GET', `/camps/${campId}`), 200).posts.find((p) => p.id === post.id);
			assert.equal(current.wp_post_id, '');
			assert.equal(current.wp_publish_at, null);
		}
		expectStatus(await call('stufenleiter', 'DELETE', `/camps/${campId}/posts/${insta.id}`), 204);
		expectStatus(await call('stufenleiter', 'DELETE', `/camps/${campId}/posts/${post.id}`), 204);

		// Members edit the program but not the camp settings.
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/members`, { user_id: ids.leiterWoelfe, role: 'member' }), 201);
		expectStatus(await call('leiterWoelfe', 'PATCH', `/camps/${campId}/activities/${activity.id}`, {
			storyboard: [{ time: '00:00', text: 'Aufwärmen', responsible: 'alle' }],
		}), 200);
		expectStatus(await call('leiterWoelfe', 'PATCH', `/camps/${campId}/categories/${ls}`, { color: '#123456' }), 403);
		expectStatus(await call('leiterWoelfe', 'DELETE', `/camps/${campId}`), 403);

		// A category in use cannot be deleted; the last manager cannot be removed.
		expectStatus(await call('stufenleiter', 'DELETE', `/camps/${campId}/categories/${ls}`), 409);
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/members/${ids.stufenleiter}`, { role: 'member' }), 409);

		// A whole department can join at once; people already in the team keep their role.
		expectStatus(await call('leiterWoelfe', 'POST', `/camps/${campId}/members`, { department: 'Pfadi', role: 'guest' }), 403);
		expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/members`, { department: 'Gibt es nicht' }), 404);
		const dept = expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/members`, { department: 'Pfadi', role: 'guest' }), 201);
		assert.ok(dept.added >= 1);
		assert.equal(expectStatus(await call('stufenleiter', 'POST', `/camps/${campId}/members`, { department: 'Pfadi', role: 'guest' }), 200).added, 0);
		const team = expectStatus(await call('stufenleiter', 'GET', `/camps/${campId}`), 200).members;
		assert.equal(team.find((m) => m.user_id === ids.leiterPfadi)?.role, 'guest');
		assert.equal(team.find((m) => m.user_id === ids.stufenleiter)?.role, 'manager');
		expectStatus(await call('stufenleiter', 'DELETE', `/camps/${campId}/members/${ids.leiterPfadi}`), 204);

		expectStatus(await call('leiterWoelfe', 'POST', `/camps/${campId}/material-items`, {
			list_id: list, activity_id: activity.id, article: 'Seil', quantity: 2, unit: 'Stk',
		}), 201);
		expectStatus(await call('stufenleiter', 'PUT', `/camps/${campId}/day-responsibles`, {
			period_id: periodId, day_offset: 1, user_ids: [ids.leiterWoelfe],
		}), 200);

		// Adding a second responsible (or day responsible) keeps the first one.
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/activities/${activity.id}`, {
			responsible_ids: [ids.stufenleiter, ids.leiterWoelfe],
		}), 200);
		expectStatus(await call('stufenleiter', 'PUT', `/camps/${campId}/day-responsibles`, {
			period_id: periodId, day_offset: 1, user_ids: [ids.leiterWoelfe, ids.stufenleiter],
		}), 200);
		const both = expectStatus(await call('stufenleiter', 'GET', `/camps/${campId}`), 200);
		assert.deepEqual([...both.activities[0].responsible_ids].sort(), [ids.stufenleiter, ids.leiterWoelfe].sort());
		assert.equal(both.day_responsibles.length, 2);
		expectStatus(await call('stufenleiter', 'PATCH', `/camps/${campId}/activities/${activity.id}`, {
			responsible_ids: [ids.stufenleiter],
		}), 200);
		expectStatus(await call('stufenleiter', 'PUT', `/camps/${campId}/day-responsibles`, {
			period_id: periodId, day_offset: 1, user_ids: [ids.leiterWoelfe],
		}), 200);

		const after = expectStatus(await call('stufenleiter', 'GET', `/camps/${campId}`), 200);
		assert.equal(after.activities[0].storyboard[0].text, 'Aufwärmen');
		assert.deepEqual(after.activities[0].responsible_ids, [ids.stufenleiter]);
		assert.equal(after.material_items.length, 1);
		assert.equal(after.day_responsibles[0].user_id, ids.leiterWoelfe);

		// Members may leave; afterwards the camp is gone for them.
		expectStatus(await call('leiterWoelfe', 'DELETE', `/camps/${campId}/members/${ids.leiterWoelfe}`), 204);
		expectStatus(await call('leiterWoelfe', 'GET', `/camps/${campId}`), 404);
	} finally {
		await call('stufenleiter', 'DELETE', `/camps/${campId}`);
	}
	expectStatus(await call('admin', 'GET', `/camps/${campId}`), 404);
});
