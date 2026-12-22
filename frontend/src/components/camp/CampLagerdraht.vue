<template>
  <section class="camp-panel">
    <div class="camp-panel-head">
      <h2>Lagerdraht</h2>
      <div class="draht-head-actions">
        <div class="draht-view" role="group" aria-label="Ansicht">
          <button type="button" :class="{ 'draht-view--on': view === 'days' }" :aria-pressed="view === 'days'" @click="view = 'days'">Pro Tag</button>
          <button type="button" :class="{ 'draht-view--on': view === 'all' }" :aria-pressed="view === 'all'" @click="view = 'all'">Alle Tage</button>
        </div>
        <select v-if="periods.length > 1 && view === 'days'" v-model="periodId" aria-label="Lagerabschnitt">
          <option v-for="p in periods" :key="p.id" :value="p.id">{{ p.description || 'Abschnitt' }} ({{ formatDateRange(p.start_date, p.end_date) }})</option>
        </select>
      </div>
    </div>
    <p class="camp-panel-desc">Pro Lagertag ein Lagerdraht mit Text und Bildergalerien, dazu beliebig viele Instagram-Posts mit Bildern und Caption.</p>
    <p v-if="!period" class="empty">Noch kein Lagerabschnitt. Lege ihn in den Einstellungen an.</p>

    <!-- Overview: newest first, like the Lagerdraht on the website -->
    <template v-else-if="view === 'all'">
      <p v-if="!allPosts.length" class="empty">Noch kein Lagerdraht.</p>
      <button v-for="post in allPosts" :key="post.id" type="button" class="draht-card" @click="openPost(post)">
        <span class="draht-card-cover">
          <CampPostImage v-if="postCoverId(post)" :camp-id="campId" :image-id="postCoverId(post)!" :alt="post.title" />
          <BookImage v-else :size="26" aria-hidden="true" />
        </span>
        <span class="draht-card-text">
          <strong>{{ post.title }}</strong>
          <small>Tag {{ dayNumber(post) }} · {{ formatPostStamp(post.created_at) }}<template v-if="instaCount(post)"> · {{ instaCount(post) }} Instagram-Post{{ instaCount(post) > 1 ? 's' : '' }}</template></small>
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
          <Check v-if="d.draht" :size="13" class="draht-day-done" aria-label="Lagerdraht vorhanden" />
          <span v-if="d.insta" class="draht-day-count" :aria-label="`${d.insta} Instagram-Posts`"><Camera :size="10" aria-hidden="true" /> {{ d.insta }}</span>
        </button>
      </nav>

      <div class="draht-day-head">
        <h3 class="form-section-title">Tag {{ currentDay?.number }} · {{ currentDay ? formatDayLabel(currentDay.date, true) : '' }}</h3>
      </div>

      <!-- The one Lagerdraht of the day -->
      <CampPostEditor
        v-if="editing === 'draht'"
        :camp-id="campId"
        :period-id="period.id"
        :day-offset="day"
        :post="draht ?? undefined"
        @close="editing = null"
        @saved="editing = null"
        @delete="draht && removePost(draht)"
      />
      <article v-else-if="draht" :id="`post-${draht.id}`" class="draht-post">
        <h3 class="draht-post-title">{{ draht.title }}</h3>
        <p class="draht-post-meta">{{ formatPostStamp(draht.created_at) }}<template v-if="draht.author_name"> · {{ draht.author_name }}</template></p>
        <template v-for="(b, i) in draht.blocks" :key="i">
          <!-- sanitizePostHtml keeps only the editor's formatting tags -->
          <div v-if="b.type === 'text'" class="draht-rich" v-html="sanitizePostHtml(b.html)" />
          <h4 v-else-if="b.type === 'heading'" class="draht-heading">{{ b.text }}</h4>
          <!-- formatPostText escapes all input; only <strong>, <em> and <br> are added -->
          <p v-else-if="b.type === 'paragraph'" class="draht-text" v-html="formatPostText(b.text)" />
          <blockquote v-else-if="b.type === 'quote'" class="draht-quote" v-html="formatPostText(b.text)" />
          <ul v-else-if="b.type === 'list'" class="draht-list">
            <li v-for="(item, j) in b.items" :key="j" v-html="formatPostText(item)" />
          </ul>
          <div v-else-if="b.type === 'images'" class="draht-gallery">
            <button
              v-for="id in existing(draht, b.image_ids)"
              :key="id"
              type="button"
              class="draht-gallery-item"
              aria-label="Bild gross anzeigen"
              @click="openLightbox(draht, id)"
            >
              <CampPostImage :camp-id="campId" :image-id="id" :alt="draht.title" />
            </button>
          </div>
        </template>
        <div v-if="canEdit" class="draht-post-actions">
          <button type="button" class="btn-secondary" @click="editing = 'draht'"><Pencil :size="14" aria-hidden="true" /> Bearbeiten</button>
        </div>
        <!-- Website (WordPress), worded like the event publication of activities -->
        <div v-if="websiteEnabled && canEdit" class="draht-website" :class="`draht-website--${websiteState(draht)}`">
          <CheckCircle2 v-if="websiteState(draht) === 'live'" :size="16" aria-hidden="true" />
          <CalendarClock v-else-if="isScheduled(draht)" :size="16" aria-hidden="true" />
          <Globe v-else :size="16" aria-hidden="true" />
          <span class="draht-website-text">
            <template v-if="draht.wp_status === 'pending'"><Loader2 :size="13" class="spin" aria-hidden="true" /> Wird veröffentlicht…</template>
            <template v-else-if="draht.wp_status === 'failed'">Veröffentlichen fehlgeschlagen: {{ draht.wp_error || 'unbekannter Fehler' }}</template>
            <template v-else-if="isScheduled(draht)">Geplant (WP) für {{ formatPostStamp(draht.wp_publish_at!) }}<template v-if="websiteState(draht) === 'outdated'">, Änderungen noch nicht aktualisiert</template>.</template>
            <template v-else-if="websiteState(draht) === 'outdated'">Veröffentlicht (WP), Änderungen seit {{ formatPostStamp(draht.wp_published_at!) }} noch nicht aktualisiert.</template>
            <template v-else-if="websiteState(draht) === 'live'">Veröffentlicht (WP) + WordPress synchronisiert, seit {{ formatPostStamp(draht.wp_published_at!) }}.</template>
            <template v-else>Noch nicht auf der Website veröffentlicht.</template>
          </span>
          <span class="draht-spacer" />
          <a
            v-if="draht.wp_post_id && config.WP_URL"
            :href="`${config.WP_URL}/wp-admin/post.php?post=${draht.wp_post_id}&action=edit`"
            target="_blank"
            rel="noopener"
            class="wp-id-link"
            title="In WordPress bearbeiten"
          >WP #{{ draht.wp_post_id }}</a>
          <a v-if="draht.wp_link && !isScheduled(draht)" :href="draht.wp_link" target="_blank" rel="noopener" class="btn-secondary btn-sm"><ExternalLink :size="13" aria-hidden="true" /> Ansehen</a>
          <button
            v-if="draht.wp_post_id"
            type="button"
            class="btn-danger btn-sm"
            :disabled="websiteBusy || draht.wp_status === 'pending'"
            @click="unpublishTarget = draht"
          >
            <Trash2 :size="13" aria-hidden="true" />
            Löschen
          </button>
          <button
            v-if="!draht.wp_post_id || isScheduled(draht)"
            type="button"
            class="btn-secondary btn-sm"
            :disabled="websiteBusy || draht.wp_status === 'pending'"
            :aria-expanded="scheduleOpen"
            @click="toggleSchedule(draht)"
          >
            <CalendarClock :size="13" aria-hidden="true" />
            {{ isScheduled(draht) ? 'Zeitpunkt ändern' : 'Planen' }}
          </button>
          <button
            v-if="isScheduled(draht)"
            type="button"
            class="btn-secondary btn-sm"
            :disabled="websiteBusy || draht.wp_status === 'pending'"
            @click="publishWebsite(draht, null)"
          >
            <Globe :size="13" aria-hidden="true" />
            Jetzt veröffentlichen
          </button>
          <button
            type="button"
            class="btn-primary btn-sm"
            :disabled="websiteBusy || draht.wp_status === 'pending'"
            @click="publishWebsite(draht)"
          >
            <Globe v-if="!draht.wp_post_id" :size="13" aria-hidden="true" />
            {{ draht.wp_status === 'pending' ? 'Wird veröffentlicht…' : (draht.wp_post_id ? 'Aktualisieren' : 'Veröffentlichen') }}
          </button>
          <form v-if="scheduleOpen" class="draht-schedule" @submit.prevent="scheduleWebsite(draht)">
            <label for="draht-publish-at">Veröffentlichen am</label>
            <input id="draht-publish-at" v-model="scheduleAt" type="datetime-local" :min="minScheduleInput()" required />
            <button type="button" class="btn-cancel btn-sm" @click="scheduleOpen = false">Abbrechen</button>
            <button type="submit" class="btn-primary btn-sm" :disabled="websiteBusy || !scheduleAt">
              <CalendarClock :size="13" aria-hidden="true" />
              Veröffentlichung planen
            </button>
          </form>
        </div>
      </article>
      <div v-else class="draht-empty">
        <BookImage :size="22" aria-hidden="true" />
        <p>Für diesen Tag gibt es noch keinen Lagerdraht.</p>
        <button v-if="canEdit" type="button" class="btn-primary" @click="editing = 'draht'">
          <Pencil :size="15" aria-hidden="true" /> Lagerdraht schreiben
        </button>
      </div>

      <!-- Extra posts for Instagram -->
      <div class="draht-day-head draht-insta-head">
        <h3 class="form-section-title"><Camera :size="14" aria-hidden="true" /> Instagram-Posts</h3>
        <button v-if="canEdit && editing !== 'insta-new'" type="button" class="btn-add" @click="editing = 'insta-new'">+ Instagram-Post</button>
      </div>
      <CampInstaEditor
        v-if="editing === 'insta-new'"
        :camp-id="campId"
        :period-id="period.id"
        :day-offset="day"
        :account="account"
        @close="editing = null"
        @saved="editing = null"
      />
      <p v-if="!instaPosts.length && editing !== 'insta-new'" class="empty">Noch keine Instagram-Posts für diesen Tag.</p>
      <div class="insta-grid">
        <template v-for="post in instaPosts" :key="post.id">
          <CampInstaEditor
            v-if="editing === post.id"
            class="insta-grid-wide"
            :camp-id="campId"
            :period-id="post.period_id"
            :day-offset="post.day_offset"
            :account="account"
            :post="post"
            @close="editing = null"
            @saved="editing = null"
            @delete="removePost(post)"
          />
          <div v-else :id="`post-${post.id}`" class="insta-item">
            <CampInstaPreview :camp-id="campId" :images="previewImages(post)" :caption="postCaption(post)" :account="account" />
            <div class="insta-actions">
              <button type="button" class="btn-secondary btn-sm" @click="copyCaption(post)">
                <Check v-if="copied === post.id" :size="13" aria-hidden="true" /><Copy v-else :size="13" aria-hidden="true" />
                {{ copied === post.id ? 'Kopiert' : 'Caption kopieren' }}
              </button>
              <button type="button" class="btn-secondary btn-sm" :disabled="!post.images.length" @click="downloadImages(post)">
                <Download :size="13" aria-hidden="true" /> Bilder
              </button>
              <button v-if="canEdit" type="button" class="btn-secondary btn-sm" @click="editing = post.id">
                <Pencil :size="13" aria-hidden="true" /> Bearbeiten
              </button>
            </div>
            <!-- Direct posting: the Meta (Instagram/Facebook) connection follows later. -->
            <div v-if="canEdit" class="insta-publish">
              <span class="insta-soon">Noch nicht verfügbar</span>
              <label><input type="checkbox" checked disabled /> Instagram</label>
              <label><input v-model="alsoFacebook[post.id]" type="checkbox" /> auch auf Facebook</label>
              <button type="button" class="btn-primary btn-sm" disabled title="Die Instagram-Verbindung ist noch nicht eingerichtet">
                <Send :size="13" aria-hidden="true" /> Posten
              </button>
              <small>Direkt posten funktioniert noch nicht, die Verbindung zu Instagram und Facebook wird noch eingerichtet. Bis dahin: Caption kopieren und Bilder herunterladen.</small>
            </div>
          </div>
        </template>
      </div>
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
  <div v-if="unpublishTarget" class="modal-backdrop" @click.self="unpublishTarget = null">
    <div class="modal" style="max-width: 420px;">
      <h2 class="modal-title modal-title--danger">Lagerdraht von der Website löschen?</h2>
      <p class="modal-warning">
        Der Beitrag «{{ unpublishTarget.title }}» wird aus WordPress gelöscht (Papierkorb).
        Der Lagerdraht im DPW bleibt erhalten und kann wieder veröffentlicht werden.
      </p>
      <div class="modal-actions">
        <button class="btn-cancel" @click="unpublishTarget = null">Abbrechen</button>
        <button class="btn-danger" :disabled="websiteBusy" @click="confirmUnpublishWebsite">
          {{ websiteBusy ? 'Wird gelöscht…' : 'Löschen' }}
        </button>
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, nextTick, onMounted, onUnmounted, ref, watch } from 'vue'
import { BookImage, CalendarClock, Camera, Check, CheckCircle2, ChevronLeft, ChevronRight, Copy, Download, ExternalLink, Globe, Loader2, Pencil, Send, Trash2, X } from 'lucide-vue-next'
import { config } from '../../config'
import ErrorAlert from '../ErrorAlert.vue'
import CampPostEditor from './CampPostEditor.vue'
import CampInstaEditor from './CampInstaEditor.vue'
import CampInstaPreview from './CampInstaPreview.vue'
import CampPostImage from './CampPostImage.vue'
import type { CampPost } from '../../types'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { apiFetch, formatApiError } from '../../composables/useApi'
import { campEditImages } from '../../composables/useCampPostSave'
import { campDayNumber, formatDateRange, formatDayLabel, periodDayCount, periodDayDate } from '../../utils/campProgram'
import { defaultScheduleInput, formatPostStamp, formatPostText, postCaption, postCoverId, postImageIds, sanitizePostHtml, toLocalInputValue } from '../../utils/campPostText'

const { current: camp, deleteResource, publishPostWebsite, unpublishPostWebsite, reloadCurrent } = useCamps()
const { canEdit, periods } = useCampLookups()

const campId = computed(() => camp.value?.camp.id ?? '')
const view = ref<'days' | 'all'>('days')
const periodId = ref('')
const day = ref(0)
const editing = ref<string | null>(null) // 'draht', 'insta-new' or an Instagram post id
const copied = ref<string | null>(null)
const alsoFacebook = ref<Record<string, boolean>>({})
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
const isInsta = (p: CampPost) => p.kind === 'instagram'
// Overview: the Lagerdraht of each day, latest day first.
const allPosts = computed(() =>
  posts.value
    .filter((p) => !isInsta(p))
    .sort((a, b) => dayNumber(b) - dayNumber(a) || b.created_at.localeCompare(a.created_at)),
)
const account = computed(() => {
  const c = camp.value?.camp
  const name = (c?.short_title || c?.title || 'lager').toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '')
  return name.replace(/[^a-z0-9._]+/g, '_').replace(/^_+|_+$/g, '').slice(0, 30) || 'lager'
})
const days = computed(() => {
  const p = period.value
  if (!p) return []
  return Array.from({ length: periodDayCount(p) }, (_, offset) => ({
    offset,
    date: periodDayDate(p, offset),
    number: campDayNumber(periods.value, p.id, offset),
    draht: posts.value.some((x) => x.period_id === p.id && x.day_offset === offset && !isInsta(x)),
    insta: posts.value.filter((x) => x.period_id === p.id && x.day_offset === offset && isInsta(x)).length,
  }))
})
const currentDay = computed(() => days.value.find((d) => d.offset === day.value))
const dayPosts = computed(() =>
  posts.value
    .filter((x) => x.period_id === period.value?.id && x.day_offset === day.value)
    .sort((a, b) => a.created_at.localeCompare(b.created_at)),
)
const draht = computed(() => dayPosts.value.find((p) => !isInsta(p)) ?? null)
const instaPosts = computed(() => dayPosts.value.filter(isInsta))

// ── Website (WordPress blog) ─────────────────────────────────────────────────
const websiteEnabled = computed(() => !!config.WP_PUBLISHING_ENABLED)
const websiteBusy = ref(false)
function isScheduled(post: CampPost): boolean {
  return !!post.wp_post_id && !!post.wp_publish_at && new Date(post.wp_publish_at).getTime() > Date.now()
}
function websiteState(post: CampPost): 'none' | 'live' | 'outdated' | 'pending' | 'failed' | 'scheduled' {
  if (post.wp_status === 'pending' || post.wp_status === 'failed') return post.wp_status
  if (!post.wp_post_id) return 'none'
  if (post.wp_published_at && post.updated_at > post.wp_published_at) return 'outdated'
  return isScheduled(post) ? 'scheduled' : 'live'
}
/** publishAt: undefined keeps a planned time, null publishes now, an ISO time schedules. */
async function publishWebsite(post: CampPost, publishAt?: string | null) {
  websiteBusy.value = true
  error.value = null
  try {
    await publishPostWebsite(post.id, publishAt)
    scheduleOpen.value = false
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    websiteBusy.value = false
  }
}
// Scheduled publication: WordPress publishes the post itself at the chosen time.
const scheduleOpen = ref(false)
const scheduleAt = ref('')
watch(day, () => (scheduleOpen.value = false))
function minScheduleInput(): string {
  return toLocalInputValue(new Date(Date.now() + 5 * 60000).toISOString())
}
function toggleSchedule(post: CampPost) {
  scheduleOpen.value = !scheduleOpen.value
  if (scheduleOpen.value)
    scheduleAt.value = isScheduled(post) ? toLocalInputValue(post.wp_publish_at!) : defaultScheduleInput()
}
function scheduleWebsite(post: CampPost) {
  const at = new Date(scheduleAt.value)
  if (Number.isNaN(at.getTime())) return
  if (at.getTime() <= Date.now() + 60000) {
    error.value = 'Der Zeitpunkt muss in der Zukunft liegen.'
    return
  }
  void publishWebsite(post, at.toISOString())
}
const unpublishTarget = ref<CampPost | null>(null)
async function confirmUnpublishWebsite() {
  const post = unpublishTarget.value
  if (!post) return
  websiteBusy.value = true
  error.value = null
  try {
    await unpublishPostWebsite(post.id)
    unpublishTarget.value = null
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    websiteBusy.value = false
  }
}
// WordPress runs in the background: reload while a publication is pending.
let pollTimer: ReturnType<typeof setInterval> | null = null
watch(
  () => posts.value.some((p) => p.wp_status === 'pending'),
  (pending) => {
    if (pending && !pollTimer) pollTimer = setInterval(() => void reloadCurrent(), 2500)
    if (!pending && pollTimer) {
      clearInterval(pollTimer)
      pollTimer = null
    }
  },
  { immediate: true },
)
onUnmounted(() => {
  if (pollTimer) clearInterval(pollTimer)
})

function instaCount(post: CampPost) {
  return posts.value.filter((p) => isInsta(p) && p.period_id === post.period_id && p.day_offset === post.day_offset).length
}
function previewImages(post: CampPost) {
  return campEditImages(post, existing(post, postImageIds(post.blocks)))
}

async function copyCaption(post: CampPost) {
  try {
    await navigator.clipboard.writeText(postCaption(post))
    copied.value = post.id
    setTimeout(() => {
      if (copied.value === post.id) copied.value = null
    }, 2000)
  } catch {
    error.value = 'Die Caption konnte nicht kopiert werden.'
  }
}

// Downloads the images in carousel order, numbered so they stay sorted.
async function downloadImages(post: CampPost) {
  error.value = null
  const ids = existing(post, postImageIds(post.blocks))
  for (const [n, id] of ids.entries()) {
    try {
      const res = await apiFetch(`/api/camps/${encodeURIComponent(campId.value)}/post-images/${encodeURIComponent(id)}`)
      if (!res.ok) throw new Error(String(res.status))
      const url = URL.createObjectURL(await res.blob())
      const a = document.createElement('a')
      a.href = url
      a.download = `tag${dayNumber(post)}-${String(n + 1).padStart(2, '0')}-${post.images.find((i) => i.id === id)?.filename ?? 'bild'}`
      a.click()
      setTimeout(() => URL.revokeObjectURL(url), 1000)
    } catch {
      error.value = 'Ein Bild konnte nicht heruntergeladen werden.'
    }
  }
}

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
  const what = isInsta(post) ? 'Instagram-Post' : `Lagerdraht «${post.title}»`
  if (!window.confirm(`${what} mit allen Bildern löschen?`)) return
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
.draht-day-done {
  color: var(--success, #16a34a);
}
.draht-day-count {
  display: inline-flex;
  align-items: center;
  gap: 2px;
}
.draht-rich {
  line-height: 1.6;
}
.draht-rich :deep(p) {
  margin: 0 0 10px;
}
.draht-rich :deep(h3) {
  margin: 16px 0 6px;
  font-size: 1rem;
  font-weight: 800;
  text-transform: uppercase;
}
.draht-rich :deep(blockquote) {
  margin: 0 0 10px;
  padding: 6px 14px;
  border-left: 3px solid var(--accent);
  color: var(--text-secondary);
  font-style: italic;
}
.draht-rich :deep(ul),
.draht-rich :deep(ol) {
  margin: 0 0 10px;
  padding-left: 22px;
}
.draht-rich :deep(a) {
  color: var(--accent);
}
.draht-empty {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 8px;
  padding: 22px 16px;
  margin-bottom: 14px;
  border: 1px dashed var(--border-strong);
  border-radius: 10px;
  color: var(--text-muted);
  text-align: center;
}
.draht-empty p {
  margin: 0;
}
.draht-insta-head {
  margin-top: 22px;
}
.draht-insta-head h3 {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}
.insta-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(260px, 1fr));
  gap: 14px;
}
.insta-grid-wide {
  grid-column: 1 / -1;
}
.insta-item {
  display: flex;
  flex-direction: column;
  gap: 8px;
}
.insta-actions {
  display: flex;
  gap: 6px;
  flex-wrap: wrap;
}
.btn-sm {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 4px 10px;
  font-size: 0.82rem;
}
.draht-website {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
  margin-top: 14px;
  padding: 10px 12px;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-elevated);
  color: var(--text-secondary);
  font-size: 0.87rem;
}
.draht-website--live {
  border-color: var(--success-color, #16a34a);
}
.draht-website--outdated {
  border-color: var(--warning-color, #b45309);
}
.draht-website--failed {
  border-color: var(--danger, #c62828);
  color: var(--danger, #c62828);
}
.draht-website--scheduled {
  border-color: var(--primary-color, #1565c0);
}
.draht-schedule {
  flex-basis: 100%;
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
  padding-top: 8px;
  border-top: 1px dashed var(--border-color, #d0d7de);
}
.draht-schedule label {
  font-weight: 600;
  font-size: 0.9em;
}
.draht-schedule input {
  padding: 4px 8px;
  border: 1px solid var(--border-color, #d0d7de);
  border-radius: 6px;
  font: inherit;
}
.draht-website-text {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}
.draht-spacer {
  flex: 1;
}
.draht-website a.btn-sm {
  text-decoration: none;
}
.spin {
  animation: draht-spin 1s linear infinite;
}
@keyframes draht-spin {
  to {
    transform: rotate(360deg);
  }
}
.insta-publish {
  display: flex;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
  padding: 8px 10px;
  border: 1px dashed var(--border-strong);
  border-radius: 8px;
  font-size: 0.85rem;
}
.insta-publish label {
  display: inline-flex;
  align-items: center;
  gap: 4px;
}
.insta-soon {
  flex-basis: 100%;
  align-self: flex-start;
  width: fit-content;
  padding: 1px 8px;
  border-radius: 999px;
  background: var(--warning-bg, #fef3c7);
  color: var(--warning-color, #b45309);
  font-size: 0.75rem;
  font-weight: 700;
}
.insta-publish small {
  flex-basis: 100%;
  color: var(--text-muted);
}
</style>
