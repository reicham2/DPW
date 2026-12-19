<template>
  <section class="camp-panel">
    <div class="camp-panel-head">
      <h2>Lagerbericht</h2>
      <select v-if="periods.length > 1" v-model="periodId" aria-label="Lagerabschnitt">
        <option v-for="p in periods" :key="p.id" :value="p.id">{{ p.description || 'Abschnitt' }} ({{ formatDateRange(p.start_date, p.end_date) }})</option>
      </select>
    </div>
    <p class="camp-panel-desc">Pro Tag Beiträge mit Titel, Text und Bildern, z. B. als Lagerblog für Eltern.</p>
    <p v-if="!period" class="empty">Noch kein Lagerabschnitt. Lege ihn in den Einstellungen an.</p>

    <template v-else>
      <nav class="report-days" aria-label="Tage">
        <button
          v-for="d in days"
          :key="d.offset"
          type="button"
          class="report-day"
          :class="{ 'report-day--active': d.offset === day }"
          :aria-pressed="d.offset === day"
          @click="day = d.offset"
        >
          <strong>{{ d.number }}.</strong> {{ formatDayLabel(d.date) }}
          <span v-if="d.count" class="report-day-count">{{ d.count }}</span>
        </button>
      </nav>

      <div class="report-day-head">
        <h3 class="form-section-title">Tag {{ currentDay?.number }} · {{ currentDay ? formatDayLabel(currentDay.date, true) : '' }}</h3>
        <button v-if="canEdit && !draft" type="button" class="btn-primary" @click="startDraft">
          <Plus :size="15" aria-hidden="true" /> Beitrag
        </button>
      </div>

      <!-- New post -->
      <form v-if="draft" class="report-post report-post--edit" @submit.prevent="saveDraft">
        <input v-model="draft.title" class="report-title-input" placeholder="Titel" maxlength="200" required aria-label="Titel" />
        <textarea v-model="draft.body" rows="6" placeholder="Was ist heute passiert?" aria-label="Text" />
        <div v-if="draft.files.length" class="report-images">
          <figure v-for="(f, i) in draft.files" :key="f.url" class="report-thumb">
            <img :src="f.url" :alt="f.file.name" />
            <button type="button" class="report-thumb-remove" aria-label="Bild entfernen" @click="removeDraftFile(i)"><X :size="13" aria-hidden="true" /></button>
          </figure>
        </div>
        <div class="report-form-actions">
          <label class="btn-secondary report-upload">
            <ImagePlus :size="15" aria-hidden="true" /> Bilder
            <input type="file" accept="image/png,image/jpeg,image/gif,image/webp" multiple hidden @change="addDraftFiles" />
          </label>
          <span class="report-spacer" />
          <button type="button" class="btn-cancel" :disabled="busy" @click="cancelDraft">Abbrechen</button>
          <button type="submit" class="btn-primary" :disabled="busy || !draft.title.trim()">{{ busy ? 'Speichern…' : 'Speichern' }}</button>
        </div>
      </form>

      <p v-if="!dayPosts.length && !draft" class="empty">Für diesen Tag gibt es noch keinen Beitrag.</p>

      <article v-for="post in dayPosts" :key="post.id" class="report-post">
        <template v-if="editing?.id === post.id">
          <input v-model="editing.title" class="report-title-input" maxlength="200" aria-label="Titel" />
          <textarea v-model="editing.body" rows="6" aria-label="Text" />
        </template>
        <template v-else>
          <h4 class="report-post-title">{{ post.title }}</h4>
          <p class="report-post-meta">{{ post.author_name ?? 'Unbekannt' }} · {{ formatStamp(post.created_at) }}</p>
          <p v-if="post.body" class="report-post-body">{{ post.body }}</p>
        </template>

        <div v-if="post.images.length" class="report-images">
          <figure v-for="img in post.images" :key="img.id" class="report-thumb">
            <button type="button" class="report-thumb-open" :aria-label="`Bild ${img.filename} gross anzeigen`" @click="lightbox = img.id">
              <CampPostImage :camp-id="campId" :image-id="img.id" :alt="img.filename" />
            </button>
            <button v-if="canEdit && editing?.id === post.id" type="button" class="report-thumb-remove" aria-label="Bild löschen" @click="removeImage(img.id)"><X :size="13" aria-hidden="true" /></button>
          </figure>
        </div>

        <div v-if="canEdit" class="report-form-actions">
          <template v-if="editing?.id === post.id">
            <label class="btn-secondary report-upload">
              <ImagePlus :size="15" aria-hidden="true" /> Bilder
              <input type="file" accept="image/png,image/jpeg,image/gif,image/webp" multiple hidden @change="addImages(post.id, $event)" />
            </label>
            <button type="button" class="btn-remove-text" :disabled="busy" @click="removePost(post.id, post.title)">Beitrag löschen</button>
            <span class="report-spacer" />
            <button type="button" class="btn-cancel" :disabled="busy" @click="editing = null">Abbrechen</button>
            <button type="button" class="btn-primary" :disabled="busy || !editing.title.trim()" @click="saveEdit">{{ busy ? 'Speichern…' : 'Speichern' }}</button>
          </template>
          <button v-else type="button" class="btn-secondary" @click="startEdit(post)"><Pencil :size="14" aria-hidden="true" /> Bearbeiten</button>
        </div>
      </article>
    </template>
    <ErrorAlert :error="error" />
  </section>

  <div v-if="lightbox" class="modal-backdrop report-lightbox" @click.self="lightbox = null">
    <div class="report-lightbox-inner">
      <CampPostImage :camp-id="campId" :image-id="lightbox" alt="Bild" />
      <button type="button" class="report-lightbox-close" aria-label="Schliessen" @click="lightbox = null"><X :size="18" aria-hidden="true" /></button>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, onUnmounted, ref, watch } from 'vue'
import { ImagePlus, Pencil, Plus, X } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import CampPostImage from './CampPostImage.vue'
import type { CampPost } from '../../types'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { formatApiError } from '../../composables/useApi'
import { campDayNumber, formatDateRange, formatDayLabel, periodDayCount, periodDayDate } from '../../utils/campProgram'
import { validateProgramImageFile } from '../../utils/programImages'

const { current: camp, createResource, updateResource, deleteResource, uploadPostImage, deletePostImage } = useCamps()
const { canEdit, periods } = useCampLookups()

const campId = computed(() => camp.value?.camp.id ?? '')
const periodId = ref('')
const day = ref(0)
const error = ref<string | null>(null)
const busy = ref(false)
const lightbox = ref<string | null>(null)
const today = new Date().toISOString().slice(0, 10)

const period = computed(() => periods.value.find((p) => p.id === periodId.value) ?? periods.value[0])

// Start on today's day while the camp runs, otherwise on the first day.
watch(periods, (list) => {
  if (list.some((p) => p.id === periodId.value)) return
  const running = list.find((p) => p.start_date <= today && today <= p.end_date)
  periodId.value = (running ?? list[0])?.id ?? ''
  day.value = running ? Math.round((Date.parse(today) - Date.parse(running.start_date)) / 86400000) : 0
}, { immediate: true })
watch(periodId, (id, old) => {
  if (old) day.value = 0
})

const posts = computed(() => camp.value?.posts ?? [])
const days = computed(() => {
  const p = period.value
  if (!p) return []
  return Array.from({ length: periodDayCount(p) }, (_, offset) => ({
    offset,
    date: periodDayDate(p, offset),
    number: campDayNumber(periods.value, p.id, offset),
    count: posts.value.filter((x) => x.period_id === p.id && x.day_offset === offset).length,
  }))
})
const currentDay = computed(() => days.value.find((d) => d.offset === day.value))
const dayPosts = computed(() =>
  posts.value.filter((x) => x.period_id === period.value?.id && x.day_offset === day.value),
)

function formatStamp(iso: string): string {
  const d = new Date(iso)
  return `${String(d.getDate()).padStart(2, '0')}.${String(d.getMonth() + 1).padStart(2, '0')}. ${String(d.getHours()).padStart(2, '0')}:${String(d.getMinutes()).padStart(2, '0')}`
}

async function run(fn: () => Promise<unknown>) {
  busy.value = true
  try {
    error.value = null
    await fn()
    return true
  } catch (e) {
    error.value = formatApiError(e)
    return false
  } finally {
    busy.value = false
  }
}

function pickImages(e: Event): File[] {
  const input = e.target as HTMLInputElement
  const files = Array.from(input.files ?? [])
  input.value = ''
  const ok: File[] = []
  for (const f of files) {
    try {
      validateProgramImageFile(f)
      ok.push(f)
    } catch (err) {
      error.value = `${f.name}: ${(err as Error).message}`
    }
  }
  return ok
}

// ── New post ─────────────────────────────────────────────────────────────────
const draft = ref<{ title: string; body: string; files: { file: File; url: string }[] } | null>(null)
function startDraft() {
  draft.value = { title: '', body: '', files: [] }
}
function addDraftFiles(e: Event) {
  if (!draft.value) return
  for (const file of pickImages(e)) draft.value.files.push({ file, url: URL.createObjectURL(file) })
}
function removeDraftFile(i: number) {
  const [f] = draft.value?.files.splice(i, 1) ?? []
  if (f) URL.revokeObjectURL(f.url)
}
function cancelDraft() {
  draft.value?.files.forEach((f) => URL.revokeObjectURL(f.url))
  draft.value = null
}
async function saveDraft() {
  const d = draft.value
  const p = period.value
  if (!d || !p || !d.title.trim()) return
  const ok = await run(async () => {
    const post = await createResource<CampPost>('posts', {
      period_id: p.id,
      day_offset: day.value,
      title: d.title.trim(),
      body: d.body,
    })
    for (const f of d.files) await uploadPostImage(post.id, f.file)
  })
  if (ok) cancelDraft()
}

// ── Edit post ────────────────────────────────────────────────────────────────
const editing = ref<{ id: string; title: string; body: string } | null>(null)
function startEdit(post: CampPost) {
  cancelDraft()
  editing.value = { id: post.id, title: post.title, body: post.body }
}
async function saveEdit() {
  const e = editing.value
  if (!e) return
  if (await run(() => updateResource('posts', e.id, { title: e.title.trim(), body: e.body }))) editing.value = null
}
function addImages(postId: string, e: Event) {
  const files = pickImages(e)
  if (files.length) void run(async () => {
    for (const f of files) await uploadPostImage(postId, f)
  })
}
function removeImage(imageId: string) {
  if (window.confirm('Bild löschen?')) void run(() => deletePostImage(imageId))
}
function removePost(id: string, title: string) {
  if (!window.confirm(`Beitrag «${title}» mit allen Bildern löschen?`)) return
  void run(async () => {
    await deleteResource('posts', id)
    editing.value = null
  })
}

onUnmounted(cancelDraft)
</script>

<style scoped>
.camp-panel {
  background: var(--card-bg);
  border: 1px solid var(--card-border);
  border-radius: 10px;
  box-shadow: var(--card-shadow);
  padding: 16px 20px 24px;
  max-width: 1100px;
  margin: 0 auto;
}
.camp-panel-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-wrap: wrap;
}
.camp-panel-head h2 {
  font-size: 1.1rem;
  font-weight: 700;
}
.camp-panel-desc {
  color: var(--text-muted);
  font-size: 0.88rem;
  margin: 4px 0 12px;
}
.report-days {
  display: flex;
  gap: 6px;
  overflow-x: auto;
  padding-bottom: 6px;
}
.report-day {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  flex-shrink: 0;
  padding: 6px 10px;
  border: 1px solid var(--border-strong);
  border-radius: 999px;
  background: var(--bg-surface);
  color: var(--text-secondary);
  font-size: 0.85rem;
  cursor: pointer;
}
.report-day--active {
  border-color: var(--accent);
  background: var(--accent-bg);
  color: var(--accent);
}
.report-day-count {
  min-width: 18px;
  padding: 0 5px;
  border-radius: 999px;
  background: var(--accent);
  color: #fff;
  font-size: 0.72rem;
  text-align: center;
}
.report-day-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  margin: 14px 0 8px;
}
.report-post {
  display: flex;
  flex-direction: column;
  gap: 8px;
  padding: 14px 16px;
  margin-bottom: 12px;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-surface);
}
.report-post--edit {
  border-color: var(--accent);
}
.report-title-input {
  font-size: 1rem;
  font-weight: 600;
}
.report-post textarea {
  width: 100%;
  resize: vertical;
}
.report-post-title {
  margin: 0;
  font-size: 1.05rem;
  font-weight: 700;
}
.report-post-meta {
  margin: 0;
  color: var(--text-muted);
  font-size: 0.8rem;
}
.report-post-body {
  margin: 0;
  white-space: pre-wrap;
  line-height: 1.5;
}
.report-images {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(140px, 1fr));
  gap: 8px;
}
.report-thumb {
  position: relative;
  margin: 0;
  aspect-ratio: 4 / 3;
}
.report-thumb img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  border-radius: 8px;
}
.report-thumb-open {
  display: block;
  width: 100%;
  height: 100%;
  padding: 0;
  border: none;
  background: none;
  cursor: zoom-in;
}
.report-thumb-remove {
  position: absolute;
  top: 4px;
  right: 4px;
  display: flex;
  padding: 4px;
  border: none;
  border-radius: 50%;
  background: rgba(0, 0, 0, 0.65);
  color: #fff;
  cursor: pointer;
}
.report-form-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.report-spacer {
  flex: 1;
}
.report-upload {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  cursor: pointer;
}
.btn-remove-text {
  border: none;
  background: none;
  color: var(--danger, #c62828);
  font-size: 0.85rem;
  cursor: pointer;
}
.report-lightbox {
  z-index: 1000;
}
.report-lightbox-inner {
  position: relative;
  width: min(92vw, 1100px);
  height: min(86vh, 800px);
}
.report-lightbox-inner :deep(.post-img) {
  object-fit: contain;
  background: transparent;
}
.report-lightbox-close {
  position: absolute;
  top: 8px;
  right: 8px;
  display: flex;
  padding: 6px;
  border: none;
  border-radius: 50%;
  background: rgba(0, 0, 0, 0.65);
  color: #fff;
  cursor: pointer;
}
</style>
