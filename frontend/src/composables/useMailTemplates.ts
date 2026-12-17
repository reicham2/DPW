import { ref } from 'vue';
import type {
	MailTemplate,
	Department,
	SentMail,
	MailDraft,
	MailComposerContext,
} from '../types';
import { getGraphAccessToken } from './useAuth';
import { apiFetch, formatApiError } from './useApi';

const BASE = '/api';

export function useMailTemplates() {
	const templates = ref<MailTemplate[]>([]);
	const loading = ref(false);
	const error = ref<string | null>(null);
	const sending = ref(false);

	async function fetchTemplates(): Promise<void> {
		loading.value = true;
		error.value = null;
		try {
			const res = await apiFetch(`${BASE}/mail-templates`);
			if (!res.ok) throw new Error(await res.text());
			templates.value = (await res.json()) as MailTemplate[];
		} catch (e) {
			error.value = formatApiError(e);
		} finally {
			loading.value = false;
		}
	}

	async function fetchTemplate(
		department: Department,
	): Promise<MailTemplate | null> {
		error.value = null;
		try {
			const res = await apiFetch(
				`${BASE}/mail-templates/${encodeURIComponent(department)}`,
			);
			if (res.status === 404) return null;
			if (!res.ok) throw new Error(await res.text());
			return (await res.json()) as MailTemplate;
		} catch (e) {
			error.value = formatApiError(e);
			return null;
		}
	}

	async function saveTemplate(
		department: Department,
		subject: string,
		body: string,
		recipients: string[] = [],
		cc: string[] = [],
	): Promise<MailTemplate | null> {
		error.value = null;
		try {
			const res = await apiFetch(
				`${BASE}/mail-templates/${encodeURIComponent(department)}`,
				{
					method: 'PUT',
					body: JSON.stringify({ subject, body, recipients, cc }),
				},
			);
			if (!res.ok) throw new Error(await res.text());
			return (await res.json()) as MailTemplate;
		} catch (e) {
			error.value = formatApiError(e);
			return null;
		}
	}

	async function createTemplate(
		name: string,
		department: Department,
		subject = '',
		body = '',
		recipients: string[] = [],
		cc: string[] = [],
		isDefault = false,
	): Promise<MailTemplate | null> {
		error.value = null;
		try {
			const res = await apiFetch(`${BASE}/mail-templates`, {
				method: 'POST',
				body: JSON.stringify({
					name,
					department,
					subject,
					body,
					recipients,
					cc,
					is_default: isDefault,
				}),
			});
			if (!res.ok) throw new Error(await res.text());
			return (await res.json()) as MailTemplate;
		} catch (e) {
			error.value = formatApiError(e);
			return null;
		}
	}

	async function updateTemplate(
		id: string,
		name: string,
		subject: string,
		body: string,
		recipients: string[] = [],
		cc: string[] = [],
		isDefault = false,
	): Promise<MailTemplate | null> {
		error.value = null;
		try {
			const res = await apiFetch(
				`${BASE}/mail-templates/${encodeURIComponent(id)}`,
				{
					method: 'PUT',
					body: JSON.stringify({
						name,
						subject,
						body,
						recipients,
						cc,
						is_default: isDefault,
					}),
				},
			);
			if (!res.ok) throw new Error(await res.text());
			return (await res.json()) as MailTemplate;
		} catch (e) {
			error.value = formatApiError(e);
			return null;
		}
	}

	async function deleteTemplate(id: string): Promise<boolean> {
		error.value = null;
		try {
			const res = await apiFetch(
				`${BASE}/mail-templates/${encodeURIComponent(id)}`,
				{ method: 'DELETE' },
			);
			if (!res.ok) throw new Error(await res.text());
			templates.value = templates.value.filter((template) => template.id !== id);
			return true;
		} catch (e) {
			error.value = formatApiError(e);
			return false;
		}
	}

	async function sendMail(
		to: string[],
		subject: string,
		bodyHtml: string,
		fromEmail: string,
		activityId?: string,
		cc: string[] = [],
		department: Department | null = null,
	): Promise<boolean> {
		sending.value = true;
		error.value = null;
		try {
			const graphToken = await getGraphAccessToken();
			const res = await apiFetch(`${BASE}/send-mail`, {
				method: 'POST',
				body: JSON.stringify({
					to,
					cc,
					subject,
					body: bodyHtml,
					from: fromEmail,
					access_token: graphToken,
					...(activityId ? { activity_id: activityId } : {}),
					...(activityId ? { department } : {}),
				}),
			});
			if (!res.ok) {
				const text = await res.text();
				throw new Error(text || `Fehler: ${res.status}`);
			}
			return true;
		} catch (e) {
			error.value = formatApiError(e);
			return false;
		} finally {
			sending.value = false;
		}
	}

	async function fetchSentMails(activityId: string): Promise<SentMail[]> {
		try {
			const res = await apiFetch(
				`${BASE}/activities/${encodeURIComponent(activityId)}/sent-mails`,
			);
			if (!res.ok) return [];
			return (await res.json()) as SentMail[];
		} catch {
			return [];
		}
	}

	async function fetchDraft(activityId: string): Promise<MailDraft | null> {
		try {
			const res = await apiFetch(
				`${BASE}/activities/${encodeURIComponent(activityId)}/mail-draft`,
			);
			if (res.status === 404) return null;
			if (!res.ok) return null;
			return (await res.json()) as MailDraft;
		} catch {
			return null;
		}
	}

	async function saveDraft(
		activityId: string,
		recipients: string[],
		subject: string,
		bodyHtml: string,
		cc: string[] = [],
	): Promise<MailDraft | null> {
		try {
			const res = await apiFetch(
				`${BASE}/activities/${encodeURIComponent(activityId)}/mail-draft`,
				{
					method: 'PUT',
					body: JSON.stringify({
						recipients,
						cc,
						subject,
						body_html: bodyHtml,
					}),
				},
			);
			if (!res.ok) return null;
			return (await res.json()) as MailDraft;
		} catch {
			return null;
		}
	}

	async function deleteDraft(activityId: string): Promise<void> {
		try {
			await apiFetch(
				`${BASE}/activities/${encodeURIComponent(activityId)}/mail-draft`,
				{ method: 'DELETE' },
			);
		} catch {
			// ignore
		}
	}

	async function fetchComposerContext(
		activityId: string,
		department?: Department,
	): Promise<MailComposerContext | null> {
		try {
			const query = department ? `?department=${encodeURIComponent(department)}` : '';
			const res = await apiFetch(
				`${BASE}/activities/${encodeURIComponent(activityId)}/mail-context${query}`,
			);
			if (!res.ok) return null;
			return (await res.json()) as MailComposerContext;
		} catch {
			return null;
		}
	}

	return {
		templates,
		loading,
		error,
		sending,
		fetchTemplates,
		fetchTemplate,
		saveTemplate,
		createTemplate,
		updateTemplate,
		deleteTemplate,
		sendMail,
		fetchSentMails,
		fetchDraft,
		saveDraft,
		deleteDraft,
		fetchComposerContext,
	};
}
