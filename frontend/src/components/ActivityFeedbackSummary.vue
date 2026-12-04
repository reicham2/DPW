<script setup lang="ts">
import { computed, ref, watch } from 'vue';
import type { Activity } from '../types';
import ErrorAlert from './ErrorAlert.vue';
import { formatApiError } from '../composables/useApi';
import { fetchFeedbackSummary, feedbackSummaryMarkdown, type ActivityFeedbackSummary } from '../composables/useFeedbackSummary';

const props = defineProps<{ activities: Activity[] }>();
const mode = ref<'all' | 'selected'>('all');
const selectedIds = ref<string[]>([]);
const summaries = ref<ActivityFeedbackSummary[] | null>(null);
const loading = ref(false);
const error = ref<string | null>(null);
let generation = 0;

const selectedActivities = computed(() => mode.value === 'all'
	? props.activities
	: props.activities.filter((activity) => selectedIds.value.includes(activity.id)));

watch(() => [mode.value, ...selectedActivities.value.map((activity) => `${activity.id}:${activity.title}:${activity.date}`)], () => {
	generation++;
	summaries.value = null;
	error.value = null;
});

async function load() {
	const current = ++generation;
	loading.value = true;
	error.value = null;
	summaries.value = null;
	try {
		const result = await fetchFeedbackSummary([...selectedActivities.value]);
		if (current === generation) summaries.value = result;
	} catch (cause) {
		if (current === generation) error.value = formatApiError(cause);
	} finally {
		loading.value = false;
	}
}

function download() {
	if (!summaries.value) return;
	const blob = new Blob([feedbackSummaryMarkdown(summaries.value)], { type: 'text/markdown;charset=utf-8' });
	const url = URL.createObjectURL(blob);
	const link = document.createElement('a');
	link.href = url;
	link.download = 'aktivitaets-feedback.md';
	document.body.appendChild(link);
	link.click();
	link.remove();
	URL.revokeObjectURL(url);
}
</script>

<template>
	<section class="feedback-summary" aria-labelledby="feedback-summary-title">
		<h2 id="feedback-summary-title">Rückmeldungen zu Aktivitäten</h2>
		<p>Wähle Aktivitäten aus dem Zeitraum und der Stufe oben und lade ihre Rückmeldungen.</p>
		<fieldset>
			<legend>Aktivitäten auswählen</legend>
			<label><input v-model="mode" type="radio" value="all"> Alle gefilterten Aktivitäten</label>
			<label><input v-model="mode" type="radio" value="selected"> Manuell auswählen</label>
		</fieldset>
		<div v-if="mode === 'selected'" class="activity-list">
			<label v-for="activity in activities" :key="activity.id">
				<input v-model="selectedIds" type="checkbox" :value="activity.id">
				{{ activity.date }} – {{ activity.title }}
			</label>
			<p v-if="!activities.length">Keine Aktivitäten für die gewählten Filter.</p>
		</div>
		<div class="actions">
			<button class="btn-primary" type="button" :disabled="loading || !selectedActivities.length" @click="load">
				{{ loading ? 'Rückmeldungen werden geladen…' : 'Rückmeldungen anzeigen' }}
			</button>
			<button v-if="summaries" class="btn-secondary" type="button" @click="download">Markdown herunterladen</button>
		</div>
		<p>Ansicht und Download enthalten Namen und persönliche Rückmeldungen. Prüfe vor dem Teilen, ob ein externer Dienst diese Daten erhalten darf.</p>
		<ErrorAlert :error="error" />
		<div v-if="summaries" class="results">
			<article v-for="summary in summaries" :key="summary.activity.id">
				<h3>{{ summary.activity.title }} – {{ summary.activity.date }}</h3>
				<p v-if="!summary.feedback.length">Keine Rückmeldungen.</p>
				<div v-for="(entry, index) in summary.feedback" :key="index" class="entry">
					<h4>{{ entry.author }} · {{ entry.rating === null ? 'Keine Bewertung' : `${entry.rating}/10` }}</h4>
					<dl>
						<template v-for="[label, value] in [['Was lief gut?', entry.positive], ['Was kann verbessert werden?', entry.improvements], ['Welche Massnahmen nehmen wir mit?', entry.action_items], ['Weitere Rückmeldung', entry.notes]]" :key="label">
							<template v-if="value.trim()"><dt>{{ label }}</dt><dd>{{ value }}</dd></template>
						</template>
					</dl>
				</div>
			</article>
		</div>
	</section>
</template>

<style scoped>
.feedback-summary { padding: 18px; background: var(--bg-elevated); border: 1px solid var(--border); border-radius: 12px; }
.feedback-summary h2 { margin-top: 0; }
.feedback-summary > p { color: var(--text-muted); }
fieldset { display: flex; flex-wrap: wrap; gap: 12px; border: 0; padding: 0; }
legend { font-weight: 600; margin-bottom: 8px; }
label { display: flex; align-items: center; gap: 8px; min-height: 40px; }
.activity-list { max-height: 240px; overflow-y: auto; margin: 8px 0; }
.actions { display: flex; flex-wrap: wrap; gap: 8px; margin-top: 12px; }
.results article { border-top: 1px solid var(--border); margin-top: 16px; }
.entry { margin-bottom: 20px; }
.entry h4 { margin-bottom: 8px; }
dt { font-weight: 600; }
dd { margin: 4px 0 12px; white-space: pre-wrap; overflow-wrap: anywhere; }
</style>
