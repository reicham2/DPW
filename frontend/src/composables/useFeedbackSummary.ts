import { apiFetch } from './useApi';
import type { Activity } from '../types';

export interface SummaryFeedback {
	author: string;
	rating: number | null;
	positive: string;
	improvements: string;
	action_items: string;
	notes: string;
}

export interface ActivityFeedbackSummary {
	activity: Activity;
	feedback: SummaryFeedback[];
}

export async function fetchFeedbackSummary(activities: Activity[]): Promise<ActivityFeedbackSummary[]> {
	const summaries: ActivityFeedbackSummary[] = [];
	for (const activity of activities) {
		const response = await apiFetch(`/api/activities/${encodeURIComponent(activity.id)}/evaluation`);
		if (!response.ok) throw new Error(await response.text());
		const evaluation = await response.json() as { feedback: SummaryFeedback[] };
		summaries.push({ activity, feedback: evaluation.feedback });
	}
	return summaries;
}

function markdownText(value: string): string {
	return value.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;')
		.replace(/([\\`*_{}\[\]()#+.!|~-])/g, '\\$1').replace(/\r?\n/g, '\n> ');
}

export function feedbackSummaryMarkdown(summaries: ActivityFeedbackSummary[]): string {
	const lines = ['# Rückmeldungen zu Aktivitäten', ''];
	for (const { activity, feedback } of summaries) {
		lines.push(`## ${markdownText(activity.title).replace(/\n> /g, ' ')} (${activity.date})`, '');
		if (!feedback.length) lines.push('Keine Rückmeldungen.', '');
		for (const entry of feedback) {
			lines.push(`### ${markdownText(entry.author).replace(/\n> /g, ' ')}`, '',
				`Bewertung: ${entry.rating === null ? 'Keine' : `${entry.rating}/10`}`, '');
			for (const [label, value] of [
				['Was lief gut?', entry.positive],
				['Was kann verbessert werden?', entry.improvements],
				['Welche Massnahmen nehmen wir mit?', entry.action_items],
				['Weitere Rückmeldung', entry.notes],
			]) {
				if (value.trim()) lines.push(`**${label}**`, '', `> ${markdownText(value)}`, '');
			}
		}
	}
	return lines.join('\n');
}
