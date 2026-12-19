<template>
  <form class="draht-editor" @submit.prevent="save">
    <div class="draht-head-fields">
      <div class="form-group">
        <label for="draht-title">Titel <small class="draht-hint">(auch auf der Webseite unter Lagerdraht)</small></label>
        <input id="draht-title" v-model="title" type="text" placeholder="z. B. Expeditionsprotokoll 05" maxlength="200" required />
      </div>
      <div class="form-group draht-cover">
        <label>Vorschaubild <small class="draht-hint">(leer = erstes Galeriebild)</small></label>
        <CampImagePicker v-model="cover" :camp-id="campId" label="Vorschaubild wählen" :max="1" @error="error = $event" />
      </div>
    </div>

    <div v-for="(s, i) in sections" :key="s.key" class="form-group draht-section">
      <div class="draht-section-head">
        <label>{{ s.type === 'text' ? 'Text' : 'Bildergalerie' }}</label>
        <span class="draht-spacer" />
        <button type="button" class="draht-icon-btn" :disabled="i === 0" title="Nach oben" aria-label="Abschnitt nach oben" @click="move(i, -1)"><ArrowUp :size="14" aria-hidden="true" /></button>
        <button type="button" class="draht-icon-btn" :disabled="i === sections.length - 1" title="Nach unten" aria-label="Abschnitt nach unten" @click="move(i, 1)"><ArrowDown :size="14" aria-hidden="true" /></button>
        <button type="button" class="draht-icon-btn" title="Abschnitt entfernen" aria-label="Abschnitt entfernen" @click="removeSection(i)"><Trash2 :size="14" aria-hidden="true" /></button>
      </div>
      <CampRichText
        v-if="s.type === 'text'"
        v-model="s.html"
        label="Text"
        placeholder="Was ist passiert? Mit «Titel» setzt du Zwischentitel wie LOGBUCH-EINTRAG:"
      />
      <CampImagePicker v-else v-model="s.images" :camp-id="campId" label="Bilder hinzufügen" @error="error = $event" />
    </div>

    <div class="draht-add-row">
      <button type="button" class="btn-add" @click="addSection('text')">+ Text</button>
      <button type="button" class="btn-add" @click="addSection('images')">+ Bildergalerie</button>
    </div>

    <ErrorAlert :error="error" />
    <div class="draht-form-actions">
      <button v-if="post" type="button" class="btn-remove-text" :disabled="busy" @click="emit('delete')">Lagerdraht löschen</button>
      <span class="draht-spacer" />
      <button type="button" class="btn-cancel" :disabled="busy" @click="emit('close')">Abbrechen</button>
      <button type="submit" class="btn-primary" :disabled="busy || !title.trim()">{{ busy ? progress || 'Speichern…' : 'Speichern' }}</button>
    </div>
  </form>
</template>

<script setup lang="ts">
import { onUnmounted, ref } from 'vue'
import { ArrowDown, ArrowUp, Trash2 } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import CampImagePicker from './CampImagePicker.vue'
import CampRichText from './CampRichText.vue'
import type { CampPost, CampPostBlock } from '../../types'
import { formatApiError } from '../../composables/useApi'
import { campEditImages, campEditKey, releaseEditImages, useCampPostSave, type CampEditImage } from '../../composables/useCampPostSave'
import { blockToHtml, isEmptyHtml } from '../../utils/campPostText'

/** Editor for the one Lagerdraht of a day: title, rich text sections and galleries. */
interface Section { key: number; type: 'text' | 'images'; html: string; images: CampEditImage[] }

const props = defineProps<{ campId: string; periodId: string; dayOffset: number; post?: CampPost }>()
const emit = defineEmits<{ close: []; saved: [postId: string]; delete: [] }>()

const { save: savePost, progress } = useCampPostSave()
const title = ref(props.post?.title ?? '')
const sections = ref<Section[]>(props.post ? toSections(props.post) : [newSection('text'), newSection('images')])
const coverId = props.post?.cover_image_id
const cover = ref<CampEditImage[]>(props.post && coverId ? campEditImages(props.post, [coverId]) : [])
const busy = ref(false)
const error = ref<string | null>(null)

function newSection(type: Section['type']): Section {
  return { key: campEditKey(), type, html: '', images: [] }
}
// Consecutive text blocks (also older plain-text ones) become one rich text section.
function toSections(post: CampPost): Section[] {
  const out: Section[] = []
  for (const b of post.blocks) {
    if (b.type === 'images') {
      out.push({ ...newSection('images'), images: campEditImages(post, b.image_ids) })
      continue
    }
    const last = out[out.length - 1]
    if (last?.type === 'text') last.html += blockToHtml(b)
    else out.push({ ...newSection('text'), html: blockToHtml(b) })
  }
  return out.length ? out : [newSection('text')]
}

function addSection(type: Section['type']) {
  sections.value.push(newSection(type))
}
function removeSection(i: number) {
  const [s] = sections.value.splice(i, 1)
  if (s) releaseEditImages(s.images)
}
function move(i: number, dir: number) {
  const [s] = sections.value.splice(i, 1)
  sections.value.splice(i + dir, 0, s)
}

async function save() {
  if (!title.value.trim()) return
  busy.value = true
  error.value = null
  try {
    const postId = await savePost({
      post: props.post,
      kind: 'draht',
      periodId: props.periodId,
      dayOffset: props.dayOffset,
      title: title.value.trim(),
      images: sections.value.flatMap((s) => s.images),
      cover: cover.value[0] ?? null,
      blocks: (idOf) =>
        sections.value.flatMap((s): CampPostBlock[] => {
          if (s.type === 'text') return isEmptyHtml(s.html) ? [] : [{ type: 'text', html: s.html }]
          const ids = s.images.map(idOf).filter((id): id is string => !!id)
          return ids.length ? [{ type: 'images', image_ids: ids }] : []
        }),
    })
    emit('saved', postId)
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    busy.value = false
  }
}

onUnmounted(() => releaseEditImages([...sections.value.flatMap((s) => s.images), ...cover.value]))
</script>

<style scoped>
.draht-editor {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding: 16px 18px;
  margin-bottom: 14px;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-elevated);
}
.draht-head-fields {
  display: grid;
  grid-template-columns: minmax(0, 1fr) 200px;
  gap: 16px;
  align-items: start;
}
@media (max-width: 640px) {
  .draht-head-fields {
    grid-template-columns: 1fr;
  }
}
.draht-cover :deep(.img-picker) {
  grid-template-columns: 1fr;
}
.draht-hint {
  color: var(--text-muted);
  font-weight: 400;
}
.draht-section-head {
  display: flex;
  align-items: center;
  gap: 2px;
}
.draht-section-head label {
  margin: 0;
}
.draht-icon-btn {
  display: inline-flex;
  padding: 4px;
  border: none;
  border-radius: 5px;
  background: none;
  color: var(--text-secondary);
  cursor: pointer;
}
.draht-icon-btn:hover:not(:disabled) {
  background: var(--dropdown-hover);
}
.draht-icon-btn:disabled {
  opacity: 0.35;
  cursor: default;
}
.draht-spacer {
  flex: 1;
}
.draht-add-row {
  display: flex;
  gap: 8px;
  flex-wrap: wrap;
  margin-bottom: 8px;
}
.draht-form-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
  margin-top: 6px;
}
.btn-remove-text {
  border: none;
  background: none;
  color: var(--danger, #c62828);
  font-size: 0.85rem;
  cursor: pointer;
}
</style>
