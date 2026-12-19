<template>
  <p v-if="!activity" class="empty">
    Dieser Block existiert nicht mehr.
    <router-link :to="programLink">Zum Programm</router-link>
  </p>
  <article v-else class="act-card">
    <header class="act-head">
      <button type="button" class="btn-back" aria-label="Zum Programm" title="Zum Programm" @click="back">
        <ArrowLeft :size="16" aria-hidden="true" />
      </button>
      <span v-if="numberLabel" class="act-number">{{ numberLabel }}</span>
      <span v-if="category" class="act-cat" :style="{ background: category.color, color: contrastText(category.color) }">{{ category.short }}</span>
      <div class="input-save-wrap act-title-wrap">
        <input
          v-model="form.title"
          class="act-title"
          aria-label="Titel"
          maxlength="200"
          :disabled="!canEdit"
          @input="touch('title')"
          @focus="focused = 'title'"
          @blur="focused = ''"
        />
        <span v-if="savedFields['title']" :key="savedFields['title']" class="field-saved-icon"><Save :size="12" aria-hidden="true" /></span>
      </div>
      <button v-if="canEdit" type="button" class="btn-danger act-delete" :disabled="deleting" title="Block löschen" @click="remove">
        <Trash2 :size="15" aria-hidden="true" /> <span class="act-delete-label">Löschen</span>
      </button>
    </header>

    <ErrorAlert :error="error" />

    <div class="act-grid">
      <div class="form-group">
        <label for="act-cat">Blockart</label>
        <select id="act-cat" :value="activity.category_id" :disabled="!canEdit" @change="saveNow({ category_id: ($event.target as HTMLSelectElement).value })">
          <option v-for="c in camp?.categories ?? []" :key="c.id" :value="c.id">{{ c.short }}: {{ c.name }}</option>
        </select>
      </div>
      <div class="form-group">
        <label for="act-state">Status</label>
        <select id="act-state" :value="activity.progress_label_id ?? ''" :disabled="!canEdit" @change="saveNow({ progress_label_id: ($event.target as HTMLSelectElement).value || null })">
          <option value="">Kein Status</option>
          <option v-for="l in camp?.progress_labels ?? []" :key="l.id" :value="l.id">{{ l.title }}</option>
        </select>
      </div>
      <div class="form-group">
        <label for="act-loc">Ort <span v-if="savedFields['location']" :key="savedFields['location']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></label>
        <input id="act-loc" v-model="form.location" maxlength="200" :disabled="!canEdit" @input="touch('location')" @focus="focused = 'location'" @blur="focused = ''" />
      </div>
    </div>

    <div class="form-group user-search-group">
      <label for="act-resp-search">Verantwortlich</label>
      <div v-if="canEdit" class="user-search-wrapper">
        <input
          id="act-resp-search"
          v-model="respSearch"
          type="text"
          placeholder="Person suchen…"
          autocomplete="off"
          @focus="respOpen = true"
          @blur="onRespBlur"
          @keydown.enter.prevent="respCandidates[0] && addResponsible(respCandidates[0].user_id)"
        />
        <div v-if="respOpen && respCandidates.length" class="user-dropdown">
          <div
            v-for="m in respCandidates"
            :key="m.user_id"
            class="user-dropdown-item"
            @mousedown.prevent="addResponsible(m.user_id)"
          >
            {{ m.display_name }}
          </div>
        </div>
      </div>
      <div v-if="activity.responsible_ids.length" class="user-chips">
        <span v-for="id in activity.responsible_ids" :key="id" class="user-chip">
          {{ memberById.get(id)?.display_name ?? 'Unbekannt' }}
          <button v-if="canEdit" type="button" class="user-chip-remove" aria-label="Verantwortliche Person entfernen" @click="removeResponsible(id)"><X :size="12" aria-hidden="true" /></button>
        </span>
      </div>
      <p v-else-if="!canEdit" class="act-empty">Niemand eingetragen</p>
    </div>

    <section class="act-section">
      <h3 class="form-section-title"><Clock :size="15" aria-hidden="true" /> Zeitpunkte</h3>
      <div v-for="e in entries" :key="e.id" class="act-entry">
        <span class="act-entry-no">{{ numbers.get(e.id) || '–' }}</span>
        <select :value="e.period_id" aria-label="Lagerabschnitt" :disabled="!canEdit || periods.length < 2" @change="moveEntryPeriod(e.id, ($event.target as HTMLSelectElement).value)">
          <option v-for="p in periods" :key="p.id" :value="p.id">{{ p.description || 'Abschnitt' }}</option>
        </select>
        <select :value="Math.floor(e.start_offset / MINUTES_PER_DAY)" aria-label="Tag" :disabled="!canEdit" @change="setEntry(e.id, 'day', ($event.target as HTMLSelectElement).value)">
          <option v-for="d in dayOptions(e.period_id)" :key="d.offset" :value="d.offset">{{ d.label }}</option>
        </select>
        <input type="time" step="900" :value="formatClock(e.start_offset)" aria-label="Von" :disabled="!canEdit" @change="setEntry(e.id, 'start', ($event.target as HTMLInputElement).value)" />
        <input type="time" step="900" :value="formatClock(e.end_offset)" aria-label="Bis" :disabled="!canEdit" @change="setEntry(e.id, 'end', ($event.target as HTMLInputElement).value)" />
        <span class="act-entry-dur">{{ formatDuration(e.end_offset - e.start_offset) }}</span>
        <button v-if="canEdit && entries.length > 1" type="button" class="btn-remove-sm" aria-label="Zeitpunkt entfernen" title="Zeitpunkt entfernen" @click="removeEntry(e.id)">
          <X :size="14" aria-hidden="true" />
        </button>
      </div>
      <button v-if="canEdit" type="button" class="btn-add" @click="addEntry">+ Zeitpunkt</button>
    </section>

    <div class="act-two">
      <section class="act-section">
        <h3 class="form-section-title"><BookOpen :size="15" aria-hidden="true" /> Roter Faden <span v-if="savedFields['story']" :key="savedFields['story']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></h3>
        <textarea v-model="form.story" rows="5" aria-label="Roter Faden" placeholder="Geschichte / Einkleidung" :disabled="!canEdit" @input="touch('story')" @focus="focused = 'story'" @blur="focused = ''" />
      </section>
      <section class="act-section">
        <h3 class="form-section-title"><ShieldCheck :size="15" aria-hidden="true" /> Sicherheitskonzept <span v-if="savedFields['safety']" :key="savedFields['safety']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></h3>
        <textarea v-model="form.safety" rows="5" aria-label="Sicherheitskonzept" placeholder="Risiken und Massnahmen" :disabled="!canEdit" @input="touch('safety')" @focus="focused = 'safety'" @blur="focused = ''" />
      </section>
    </div>

    <section class="act-section">
      <h3 class="form-section-title"><ListOrdered :size="15" aria-hidden="true" /> Programm <span v-if="savedFields['storyboard']" :key="savedFields['storyboard']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></h3>
      <div class="table-scroll">
        <table class="act-table">
          <thead>
            <tr><th class="col-time">Zeit</th><th>Ablauf</th><th class="col-resp">Wer</th><th v-if="canEdit" class="col-act" /></tr>
          </thead>
          <tbody>
            <tr v-for="(row, i) in form.storyboard" :key="i">
              <td><input v-model="row.time" aria-label="Zeit" placeholder="00:15" :disabled="!canEdit" @input="touch('storyboard')" @focus="focused = 'storyboard'" @blur="focused = ''" /></td>
              <td><textarea v-model="row.text" rows="2" aria-label="Ablauf" :disabled="!canEdit" @input="touch('storyboard')" @focus="focused = 'storyboard'" @blur="focused = ''" /></td>
              <td><input v-model="row.responsible" aria-label="Wer" :disabled="!canEdit" @input="touch('storyboard')" @focus="focused = 'storyboard'" @blur="focused = ''" /></td>
              <td v-if="canEdit" class="act-row-actions">
                <button type="button" class="act-move" :disabled="i === 0" aria-label="Nach oben" title="Nach oben" @click="moveRow(i, -1)"><ChevronUp :size="14" aria-hidden="true" /></button>
                <button type="button" class="act-move" :disabled="i === form.storyboard.length - 1" aria-label="Nach unten" title="Nach unten" @click="moveRow(i, 1)"><ChevronDown :size="14" aria-hidden="true" /></button>
                <button type="button" class="btn-remove-sm" aria-label="Zeile entfernen" title="Zeile entfernen" @click="removeRow(i)"><X :size="14" aria-hidden="true" /></button>
              </td>
            </tr>
            <tr v-if="!form.storyboard.length"><td :colspan="canEdit ? 4 : 3" class="act-empty">Noch kein Ablauf erfasst.</td></tr>
          </tbody>
        </table>
      </div>
      <button v-if="canEdit" type="button" class="btn-add" @click="addRow">+ Zeile</button>
    </section>

    <section class="act-section">
      <h3 class="form-section-title"><Package :size="15" aria-hidden="true" /> Material</h3>
      <CampMaterialTable :items="materialItems" :activity-id="activity.id" />
    </section>

    <section class="act-section">
      <h3 class="form-section-title"><StickyNote :size="15" aria-hidden="true" /> Notizen <span v-if="savedFields['notes']" :key="savedFields['notes']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></h3>
      <textarea v-model="form.notes" rows="3" aria-label="Notizen" :disabled="!canEdit" @input="touch('notes')" @focus="focused = 'notes'" @blur="focused = ''" />
    </section>
  </article>
</template>

<script setup lang="ts">
import { computed, reactive, ref, watch } from 'vue'
import { useRouter } from 'vue-router'
import { ArrowLeft, BookOpen, ChevronDown, ChevronUp, Clock, ListOrdered, Package, Save, ShieldCheck, StickyNote, Trash2, X } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import CampMaterialTable from './CampMaterialTable.vue'
import type { CampStoryboardRow } from '../../types'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { useAutosave } from '../../composables/useAutosave'
import { useSavedIndicator } from '../../composables/useSavedIndicator'
import { formatApiError } from '../../composables/useApi'
import {
  MINUTES_PER_DAY,
  campDayNumber,
  formatClock,
  formatDayLabel,
  formatDuration,
  parseClock,
  periodDayCount,
  periodDayDate,
} from '../../utils/campProgram'
import { contrastText } from '../../utils/campLabels'

type TextField = 'title' | 'location' | 'story' | 'safety' | 'notes' | 'storyboard'

const props = defineProps<{ activityId: string }>()
const router = useRouter()
const { current: camp, updateResource, deleteResource, createResource } = useCamps()
const { canEdit, categoryById, activityById, periods, numbers, entriesByActivity } = useCampLookups()

const activity = computed(() => activityById.value.get(props.activityId))
const category = computed(() => (activity.value ? categoryById.value.get(activity.value.category_id) : undefined))
const entries = computed(() => [...(entriesByActivity.value.get(props.activityId) ?? [])].sort((a, b) => a.start_offset - b.start_offset))
const numberLabel = computed(() => entries.value.map((e) => numbers.value.get(e.id)).filter(Boolean).join(', '))
const materialItems = computed(() => (camp.value?.material_items ?? []).filter((i) => i.activity_id === props.activityId))
const programLink = computed(() => `/camp/${camp.value?.camp.id ?? ''}/program`)

const error = ref<string | null>(null)
const deleting = ref(false)
const focused = ref('')
const pending = new Set<TextField>()
const form = reactive({ title: '', location: '', story: '', safety: '', notes: '', storyboard: [] as CampStoryboardRow[] })

const { savedFields, markFieldDirty, showSavedIndicator } = useSavedIndicator()
const { scheduleAutoSave, flushAutoSave } = useAutosave(async () => {
  if (!pending.size || !activity.value) return
  const fields = [...pending]
  pending.clear()
  const patch: Record<string, unknown> = {}
  for (const f of fields) patch[f] = f === 'storyboard' ? form.storyboard.map((r) => ({ time: r.time ?? '', text: r.text ?? '', responsible: r.responsible ?? '' })) : form[f]
  try {
    await updateResource('activities', props.activityId, patch)
    error.value = null
    showSavedIndicator()
  } catch (e) {
    for (const f of fields) pending.add(f)
    error.value = formatApiError(e)
  }
})

// Take server values (also live changes of others) for fields the user is not editing.
watch(activity, (a) => {
  if (!a) return
  for (const f of ['title', 'location', 'story', 'safety', 'notes'] as const) {
    if (!pending.has(f) && focused.value !== f) form[f] = a[f]
  }
  if (!pending.has('storyboard') && focused.value !== 'storyboard') form.storyboard = (a.storyboard ?? []).map((r) => ({ ...r }))
}, { immediate: true })

function touch(field: TextField) {
  pending.add(field)
  markFieldDirty(field)
  scheduleAutoSave()
}

async function saveNow(patch: Record<string, unknown>) {
  try {
    await updateResource('activities', props.activityId, patch)
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  }
}

// ── Responsibles: search the camp team like the responsibles of activities ──
const respSearch = ref('')
const respOpen = ref(false)
const memberById = computed(() => new Map((camp.value?.members ?? []).map((m) => [m.user_id, m])))
const respCandidates = computed(() => {
  const q = respSearch.value.trim().toLowerCase()
  const taken = new Set(activity.value?.responsible_ids ?? [])
  return (camp.value?.members ?? []).filter(
    (m) => !taken.has(m.user_id) && (q === '' || m.display_name.toLowerCase().includes(q)),
  )
})
function addResponsible(userId: string) {
  if (!activity.value || activity.value.responsible_ids.includes(userId)) return
  respSearch.value = ''
  respOpen.value = false
  void saveNow({ responsible_ids: [...activity.value.responsible_ids, userId] })
}
function removeResponsible(userId: string) {
  if (!activity.value) return
  void saveNow({ responsible_ids: activity.value.responsible_ids.filter((id) => id !== userId) })
}
function onRespBlur() {
  setTimeout(() => {
    respOpen.value = false
    respSearch.value = ''
  }, 200)
}

// ── Storyboard rows ──────────────────────────────────────────────────────────
function addRow() {
  form.storyboard.push({ time: '', text: '', responsible: '' })
  touch('storyboard')
}
function removeRow(i: number) {
  form.storyboard.splice(i, 1)
  touch('storyboard')
}
function moveRow(i: number, dir: number) {
  const [row] = form.storyboard.splice(i, 1)
  form.storyboard.splice(i + dir, 0, row)
  touch('storyboard')
}

// ── Schedule entries ─────────────────────────────────────────────────────────
function dayOptions(periodId: string) {
  const p = periods.value.find((x) => x.id === periodId)
  if (!p) return []
  return Array.from({ length: periodDayCount(p) }, (_, offset) => ({
    offset,
    label: `${campDayNumber(periods.value, p.id, offset)}. ${formatDayLabel(periodDayDate(p, offset))}`,
  }))
}

async function patchEntry(id: string, patch: Record<string, unknown>) {
  try {
    await updateResource('schedule-entries', id, patch)
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  }
}

function setEntry(id: string, what: 'day' | 'start' | 'end', value: string) {
  const e = entries.value.find((x) => x.id === id)
  if (!e) return
  const day = Math.floor(e.start_offset / MINUTES_PER_DAY)
  const length = e.end_offset - e.start_offset
  if (what === 'day') {
    const start = Number(value) * MINUTES_PER_DAY + (e.start_offset - day * MINUTES_PER_DAY)
    void patchEntry(id, { start_offset: start, end_offset: start + length })
    return
  }
  const minutes = parseClock(value)
  if (minutes === null) return
  if (what === 'start') {
    const start = day * MINUTES_PER_DAY + minutes
    void patchEntry(id, { start_offset: start, end_offset: start + length })
  } else {
    let end = day * MINUTES_PER_DAY + minutes
    if (end <= e.start_offset) end += MINUTES_PER_DAY
    void patchEntry(id, { end_offset: end })
  }
}

function moveEntryPeriod(id: string, periodId: string) {
  const e = entries.value.find((x) => x.id === id)
  if (!e) return
  const length = e.end_offset - e.start_offset
  const start = e.start_offset % MINUTES_PER_DAY
  void patchEntry(id, { period_id: periodId, start_offset: start, end_offset: start + length })
}

async function addEntry() {
  const last = entries.value[entries.value.length - 1]
  const p = periods.value[0]
  if (!p) return
  const periodId = last?.period_id ?? p.id
  const period = periods.value.find((x) => x.id === periodId) ?? p
  const days = periodDayCount(period)
  const base = last ? last.start_offset + MINUTES_PER_DAY : 8 * 60
  const start = base + 60 <= days * MINUTES_PER_DAY ? base : (last?.start_offset ?? 8 * 60) % MINUTES_PER_DAY
  const length = last ? last.end_offset - last.start_offset : 60
  try {
    await createResource('schedule-entries', { activity_id: props.activityId, period_id: periodId, start_offset: start, end_offset: start + length })
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  }
}

async function removeEntry(id: string) {
  try {
    await deleteResource('schedule-entries', id)
  } catch (e) {
    error.value = formatApiError(e)
  }
}

async function back() {
  await flushAutoSave()
  void router.push(programLink.value)
}

async function remove() {
  if (!window.confirm(`Block «${activity.value?.title}» mit Programm und Material löschen?`)) return
  deleting.value = true
  try {
    pending.clear()
    await deleteResource('activities', props.activityId)
    void router.push(programLink.value)
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    deleting.value = false
  }
}
</script>

<style scoped>
.act-card {
  background: var(--card-bg);
  border: 1px solid var(--card-border);
  border-radius: 10px;
  box-shadow: var(--card-shadow);
  padding: 16px 20px 24px;
  max-width: 1100px;
  margin: 0 auto;
}
.act-head {
  display: flex;
  align-items: center;
  gap: 10px;
  margin-bottom: 14px;
}
.act-number {
  font-weight: 700;
  color: var(--text-secondary);
  white-space: nowrap;
}
.act-cat {
  border-radius: 999px;
  padding: 2px 10px;
  font-size: 0.8rem;
  font-weight: 700;
}
.act-title-wrap {
  flex: 1;
  min-width: 0;
}
.act-title {
  width: 100%;
  font-size: 1.3rem;
  font-weight: 700;
  border: 1px solid transparent;
  border-radius: 8px;
  padding: 4px 8px;
  background: transparent;
  color: var(--text-primary);
}
.act-title:hover:not(:disabled),
.act-title:focus {
  border-color: var(--input-border);
  background: var(--input-bg);
}
.act-delete {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}
.act-grid {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 12px;
}
.act-label {
  display: block;
  font-size: 0.85rem;
  font-weight: 600;
  color: var(--text-secondary);
  margin-bottom: 6px;
}
.act-empty {
  margin: 0;
  color: var(--text-muted);
  font-size: 0.85rem;
}
.act-section {
  margin-top: 18px;
}
.act-section h3 {
  display: flex;
  align-items: center;
  gap: 6px;
}
.act-section textarea,
.act-table input,
.act-table textarea,
.act-entry select,
.act-entry input {
  width: 100%;
  padding: 7px 9px;
  border: 1px solid var(--input-border);
  border-radius: 7px;
  background: var(--input-bg);
  color: var(--input-color);
  font: inherit;
  font-size: 0.9rem;
}
.act-section textarea {
  resize: vertical;
}
.act-two {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 16px;
}
.act-entry {
  display: grid;
  grid-template-columns: 44px minmax(0, 1fr) minmax(0, 1.2fr) 130px 130px 80px 28px;
  gap: 6px;
  align-items: center;
  margin-bottom: 6px;
}
.act-entry-no {
  font-weight: 700;
  font-size: 0.85rem;
}
.act-entry-dur {
  font-size: 0.8rem;
  color: var(--text-muted);
}
.table-scroll {
  overflow-x: auto;
}
.act-table {
  width: 100%;
  border-collapse: collapse;
}
.act-table th {
  text-align: left;
  font-size: 0.8rem;
  color: var(--text-muted);
  padding: 4px;
}
.act-table td {
  padding: 3px 4px;
  vertical-align: top;
}
.col-time {
  width: 90px;
}
.col-resp {
  width: 160px;
}
.col-act {
  width: 104px;
}
.act-row-actions {
  display: flex;
  gap: 4px;
}
.act-move {
  width: 32px;
  height: 36px;
  display: flex;
  align-items: center;
  justify-content: center;
  border: 1px solid var(--border-strong);
  border-radius: 6px;
  background: var(--bg-surface);
  color: var(--text-secondary);
  cursor: pointer;
}
.act-move:disabled {
  opacity: 0.4;
  cursor: default;
}
.act-empty {
  color: var(--text-muted);
  font-size: 0.88rem;
  padding: 8px 4px;
}
@media (max-width: 760px) {
  .act-grid,
  .act-two {
    grid-template-columns: 1fr;
  }
  .act-entry {
    grid-template-columns: 40px 1fr 1fr;
  }
  .act-delete-label {
    display: none;
  }
}
</style>
