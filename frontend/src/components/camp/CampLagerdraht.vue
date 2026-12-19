<template>
  <section class="camp-panel">
    <div class="camp-panel-head">
      <h2>Lagerdraht</h2>
      <div class="draht-head-actions">
        <div class="draht-view" role="group" aria-label="Ansicht">
          <button type="button" :class="{ 'draht-view--on': view === 'days' }" :aria-pressed="view === 'days'" @click="view = 'days'">Pro Tag</button>
          <button type="button" :class="{ 'draht-view--on': view === 'all' }" :aria-pressed="view === 'all'" @click="view = 'all'">Alle Beiträge</button>
        </div>
        <select v-if="periods.length > 1 && view === 'days'" v-model="periodId" aria-label="Lagerabschnitt">
          <option v-for="p in periods" :key="p.id" :value="p.id">{{ p.description || 'Abschnitt' }} ({{ formatDateRange(p.start_date, p.end_date) }})</option>
        </select>
      </div>
    </div>
    <p class="camp-panel-desc">Beiträge pro Lagertag mit Titel, Text, Zwischentiteln, Listen, Zitaten und Bildergalerien, z. B. für Eltern.</p>
    <p v-if="!period" class="empty">Noch kein Lagerabschnitt. Lege ihn in den Einstellungen an.</p>

    <!-- Overview: newest first, like the Lagerdraht on the website -->
    <template v-else-if="view === 'all'">
      <p v-if="!allPosts.length" class="empty">Noch keine Beiträge.</p>
      <button v-for="post in allPosts" :key="post.id" type="button" class="draht-card" @click="openPost(post)">
        <span class="draht-card-cover">
          <CampPostImage v-if="postCoverId(post)" :camp-id="campId" :image-id="postCoverId(post)!" :alt="post.title" />
          <BookImage v-else :size="26" aria-hidden="true" />
        </span>
        <span class="draht-card-text">
          <strong>{{ post.title }}</strong>
          <small>Tag {{ dayNumber(post) }} · {{ formatPostStamp(post.created_at) }}</small>
        </span>
      </button>
    </template>

    <template v-else>
      <nav class="draht-days" aria-label="Tage">
        <button
          v-for="d in days"
          :key="d.offset"
          type="button"
          class="draht-day"
          :class="{ 'draht-day--active': d.offset === day }"
          :aria-pressed="d.offset === day"
          @click="day = d.offset"
        >
          <strong>{{ d.number }}.</strong> {{ formatDayLabel(d.date) }}
          <span v-if="d.count" class="draht-day-count">{{ d.count }}</span>
        </button>
      </nav>

      <div class="draht-day-head">
        <h3 class="form-section-title">Tag {{ currentDay?.number }} · {{ currentDay ? formatDayLabel(currentDay.date, true) : '' }}</h3>
        <button v-if="canEdit && editing !== 'new'" type="button" class="btn-primary" @click="editing = 'new'">
          <Plus :size="15" aria-hidden="true" /> Beitrag
        </button>
      </div>

      <CampPostEditor
        v-if="editing === 'new'"
        :camp-id="campId"
        :period-id="period.id"
        :day-offset="day"
        @close="editing = null"
        @saved="editing = null"
      />

      <p v-if="!dayPosts.length && editing !== 'new'" class="empty">Für diesen Tag gibt es noch keinen Beitrag.</p>

      <template v-for="post in dayPosts" :key="post.id">
        <CampPostEditor
          v-if="editing === post.id"
          :camp-id="campId"
          :period-id="post.period_id"
          :day-offset="post.day_offset"
          :post="post"
          @close="editing = null"
          @saved="editing = null"
          @delete="removePost(post)"
        />
        <article v-else :id="`post-${post.id}`" class="draht-post">
          <h3 class="draht-post-title">{{ post.title }}</h3>
          <p class="draht-post-meta">{{ formatPostStamp(post.created_at) }}<template v-if="post.author_name"> · {{ post.author_name }}</template></p>
          <template v-for="(b, i) in post.blocks" :key="i">
            <h4 v-if="b.type === 'heading'" class="draht-heading">{{ b.text }}</h4>
            <!-- formatPostText escapes all input; only <strong>, <em> and <br> are added -->
            <p v-else-if="b.type === 'paragraph'" class="draht-text" v-html="formatPostText(b.text)" />
            <blockquote v-else-if="b.type === 'quote'" class="draht-quote" v-html="formatPostText(b.text)" />
            <ul v-else-if="b.type === 'list'" class="draht-list">
              <li v-for="(item, j) in b.items" :key="j" v-html="formatPostText(item)" />
            </ul>
            <div v-else-if="b.type === 'images'" class="draht-gallery">
              <button
                v-for="id in existing(post, b.image_ids)"
                :key="id"
                type="button"
                class="draht-gallery-item"
                aria-label="Bild gross anzeigen"
                @click="openLightbox(post, id)"
              >
                <CampPostImage :camp-id="campId" :image-id="id" :alt="post.title" />
              </button>
            </div>
          </template>
          <div v-if="canEdit" class="draht-post-actions">
            <button type="button" class="btn-secondary" @click="editing = post.id"><Pencil :size="14" aria-hidden="true" /> Bearbeiten</button>
          </div>
        </article>
      </template>
    </template>
    <ErrorAlert :error="error" />
  </section>

  <div v-if="lightbox" class="modal-backdrop draht-lightbox" @click.self="lightbox = null" @keydown.esc="lightbox = null">
    <div class="draht-lightbox-inner">
      <CampPostImage :camp-id="campId" :image-id="lightbox.ids[lightbox.index]" alt="Bild" />
      <button v-if="lightbox.ids.length > 1" type="button" class="draht-lb-btn draht-lb-prev" aria-label="Vorheriges Bild" @click="step(-1)"><ChevronLeft :size="22" aria-hidden="true" /></button>
      <button v-if="lightbox.ids.length > 1" type="button" class="draht-lb-btn draht-lb-next" aria-label="Nächstes Bild" @click="step(1)"><ChevronRight :size="22" aria-hidden="true" /></button>
      <button type="button" class="draht-lb-btn draht-lb-close" aria-label="Schliessen" @click="lightbox = null"><X :size="18" aria-hidden="true" /></button>
      <span class="draht-lb-count">{{ lightbox.index + 1 }} / {{ lightbox.ids.length }}</span>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, nextTick, onMounted, onUnmounted, ref, watch } from 'vue'
import { BookImage, ChevronLeft, ChevronRight, Pencil, Plus, X } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import CampPostEditor from './CampPostEditor.vue'
import CampPostImage from './CampPostImage.vue'
import type { CampPost } from '../../types'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { formatApiError } from '../../composables/useApi'
import { campDayNumber, formatDateRange, formatDayLabel, periodDayCount, periodDayDate } from '../../utils/campProgram'
import { formatPostStamp, formatPostText, postCoverId, postImageIds } from '../../utils/campPostText'

const { current: camp, deleteResource } = useCamps()
const { canEdit, periods } = useCampLookups()

const campId = computed(() => camp.value?.camp.id ?? '')
const view = ref<'days' | 'all'>('days')
const periodId = ref('')
const day = ref(0)
const editing = ref<string | null>(null) // 'new' or a post id
const error = ref<string | null>(null)
const lightbox = ref<{ ids: string[]; index: number } | null>(null)
const today = new Date().toISOString().slice(0, 10)

const period = computed(() => periods.value.find((p) => p.id === periodId.value) ?? periods.value[0])

// Start on today's day while the camp runs, otherwise on the first day.
watch(periods, (list) => {
  if (list.some((p) => p.id === periodId.value)) return
  const running = list.find((p) => p.start_date <= today && today <= p.end_date)
  periodId.value = (running ?? list[0])?.id ?? ''
  day.value = running ? Math.round((Date.parse(today) - Date.parse(running.start_date)) / 86400000) : 0
}, { immediate: true })
watch([periodId, day], () => {
  editing.value = null
})

const posts = computed(() => camp.value?.posts ?? [])
const allPosts = computed(() => [...posts.value].sort((a, b) => b.created_at.localeCompare(a.created_at)))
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
  posts.value
    .filter((x) => x.period_id === period.value?.id && x.day_offset === day.value)
    .sort((a, b) => a.created_at.localeCompare(b.created_at)),
)

function dayNumber(post: CampPost) {
  return campDayNumber(periods.value, post.period_id, post.day_offset)
}
function existing(post: CampPost, ids: string[]) {
  const known = new Set(post.images.map((i) => i.id))
  return ids.filter((id) => known.has(id))
}

async function openPost(post: CampPost) {
  periodId.value = post.period_id
  view.value = 'days'
  await nextTick()
  day.value = post.day_offset
  await nextTick()
  document.getElementById(`post-${post.id}`)?.scrollIntoView({ behavior: 'smooth', block: 'start' })
}

function openLightbox(post: CampPost, id: string) {
  const ids = existing(post, postImageIds(post.blocks))
  lightbox.value = { ids, index: Math.max(0, ids.indexOf(id)) }
}
function step(dir: number) {
  const lb = lightbox.value
  if (lb) lb.index = (lb.index + dir + lb.ids.length) % lb.ids.length
}
function onKey(e: KeyboardEvent) {
  if (!lightbox.value) return
  if (e.key === 'Escape') lightbox.value = null
  else if (e.key === 'ArrowLeft') step(-1)
  else if (e.key === 'ArrowRight') step(1)
}
onMounted(() => document.addEventListener('keydown', onKey))
onUnmounted(() => document.removeEventListener('keydown', onKey))

async function removePost(post: CampPost) {
  if (!window.confirm(`Beitrag «${post.title}» mit allen Bildern löschen?`)) return
  try {
    error.value = null
    await deleteResource('posts', post.id)
    editing.value = null
  } catch (e) {
    error.value = formatApiError(e)
  }
}
</script>

<style scoped>
.camp-panel {
  background: var(--card-bg);
  border: 1px solid var(--card-border);
  border-radius: 10px;
  box-shadow: var(--card-shadow);
  padding: 16px 20px 24px;
  max-width: 900px;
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
.draht-head-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.draht-view {
  display: inline-flex;
  border: 1px solid var(--border-strong);
  border-radius: 8px;
  overflow: hidden;
}
.draht-view button {
  padding: 5px 12px;
  border: none;
  background: var(--bg-surface);
  color: var(--text-secondary);
  font-size: 0.85rem;
  cursor: pointer;
}
.draht-view button.draht-view--on {
  background: var(--accent-bg);
  color: var(--accent);
  font-weight: 600;
}
.draht-days {
  display: flex;
  gap: 6px;
  overflow-x: auto;
  padding-bottom: 6px;
}
.draht-day {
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
.draht-day--active {
  border-color: var(--accent);
  background: var(--accent-bg);
  color: var(--accent);
}
.draht-day-count {
  min-width: 18px;
  padding: 0 5px;
  border-radius: 999px;
  background: var(--accent);
  color: #fff;
  font-size: 0.72rem;
  text-align: center;
}
.draht-day-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  margin: 14px 0 8px;
}
.draht-post {
  padding: 18px 20px;
  margin-bottom: 14px;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-surface);
}
.draht-post-title {
  margin: 0;
  font-size: 1.35rem;
  font-weight: 800;
  text-transform: uppercase;
  letter-spacing: 0.01em;
}
.draht-post-meta {
  margin: 2px 0 12px;
  color: var(--text-muted);
  font-size: 0.85rem;
}
.draht-heading {
  margin: 16px 0 6px;
  font-size: 1rem;
  font-weight: 800;
  text-transform: uppercase;
}
.draht-text {
  margin: 0 0 10px;
  line-height: 1.6;
}
.draht-quote {
  margin: 0 0 10px;
  padding: 6px 14px;
  border-left: 3px solid var(--accent);
  color: var(--text-secondary);
  font-style: italic;
  line-height: 1.6;
}
.draht-list {
  margin: 0 0 10px;
  padding-left: 22px;
  line-height: 1.6;
}
.draht-gallery {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(150px, 1fr));
  gap: 6px;
  margin: 6px 0 14px;
}
.draht-gallery-item {
  aspect-ratio: 4 / 3;
  padding: 0;
  border: none;
  background: none;
  cursor: zoom-in;
}
.draht-post-actions {
  margin-top: 8px;
}
.draht-card {
  display: flex;
  align-items: center;
  gap: 14px;
  width: 100%;
  padding: 10px;
  margin-bottom: 10px;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-surface);
  color: var(--text-primary);
  text-align: left;
  cursor: pointer;
}
.draht-card:hover {
  border-color: var(--accent);
}
.draht-card-cover {
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
  width: 132px;
  aspect-ratio: 4 / 3;
  border-radius: 8px;
  background: var(--accent-bg);
  color: var(--accent);
  overflow: hidden;
}
.draht-card-text {
  display: flex;
  flex-direction: column;
  gap: 4px;
}
.draht-card-text strong {
  font-size: 1.05rem;
  text-transform: uppercase;
}
.draht-card-text small {
  color: var(--text-muted);
}
.draht-lightbox {
  z-index: 1000;
}
.draht-lightbox-inner {
  position: relative;
  width: min(92vw, 1100px);
  height: min(86vh, 800px);
}
.draht-lightbox-inner :deep(.post-img) {
  object-fit: contain;
  background: transparent;
}
.draht-lb-btn {
  position: absolute;
  display: flex;
  padding: 8px;
  border: none;
  border-radius: 50%;
  background: rgba(0, 0, 0, 0.65);
  color: #fff;
  cursor: pointer;
}
.draht-lb-close {
  top: 8px;
  right: 8px;
}
.draht-lb-prev {
  top: 50%;
  left: 8px;
  transform: translateY(-50%);
}
.draht-lb-next {
  top: 50%;
  right: 8px;
  transform: translateY(-50%);
}
.draht-lb-count {
  position: absolute;
  bottom: 10px;
  left: 50%;
  transform: translateX(-50%);
  padding: 2px 10px;
  border-radius: 999px;
  background: rgba(0, 0, 0, 0.65);
  color: #fff;
  font-size: 0.8rem;
}
@media (max-width: 640px) {
  .draht-card-cover {
    width: 96px;
  }
  .draht-post {
    padding: 14px;
  }
}
</style>
