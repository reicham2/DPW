<template>
  <form class="draht-editor" @submit.prevent="save">
    <input v-model="title" class="draht-title-input" placeholder="Titel, z. B. Expeditionsprotokoll #05" maxlength="200" required aria-label="Titel" />

    <div v-for="(b, i) in blocks" :key="b.key" class="draht-block">
      <div class="draht-block-head">
        <span class="draht-block-type">{{ BLOCK_LABELS[b.type] }}</span>
        <template v-if="b.type === 'paragraph' || b.type === 'quote' || b.type === 'list'">
          <button type="button" class="draht-icon-btn" title="Fett" aria-label="Fett" @click="wrap(i, '**')"><Bold :size="14" aria-hidden="true" /></button>
          <button type="button" class="draht-icon-btn" title="Kursiv" aria-label="Kursiv" @click="wrap(i, '*')"><Italic :size="14" aria-hidden="true" /></button>
        </template>
        <span class="draht-spacer" />
        <button type="button" class="draht-icon-btn" :disabled="i === 0" title="Nach oben" aria-label="Baustein nach oben" @click="move(i, -1)"><ArrowUp :size="14" aria-hidden="true" /></button>
        <button type="button" class="draht-icon-btn" :disabled="i === blocks.length - 1" title="Nach unten" aria-label="Baustein nach unten" @click="move(i, 1)"><ArrowDown :size="14" aria-hidden="true" /></button>
        <button type="button" class="draht-icon-btn" title="Baustein entfernen" aria-label="Baustein entfernen" @click="removeBlock(i)"><X :size="14" aria-hidden="true" /></button>
      </div>

      <input v-if="b.type === 'heading'" v-model="b.text" class="draht-heading-input" placeholder="Zwischentitel, z. B. LOGBUCH-EINTRAG:" maxlength="200" aria-label="Zwischentitel" />
      <textarea
        v-else-if="b.type !== 'images'"
        :ref="(el) => (textareas[i] = el as HTMLTextAreaElement | null)"
        v-model="b.text"
        :rows="b.type === 'list' ? 4 : 5"
        :placeholder="PLACEHOLDERS[b.type]"
        :aria-label="BLOCK_LABELS[b.type]"
      />
      <div v-else class="draht-gallery draht-gallery--edit">
        <figure v-for="(img, j) in b.images" :key="img.key" class="draht-thumb">
          <img v-if="img.url" :src="img.url" :alt="img.name" />
          <CampPostImage v-else-if="img.id" :camp-id="campId" :image-id="img.id" :alt="img.name" />
          <button type="button" class="draht-thumb-remove" aria-label="Bild entfernen" @click="b.images.splice(j, 1)"><X :size="13" aria-hidden="true" /></button>
        </figure>
        <label class="draht-add-images">
          <ImagePlus :size="18" aria-hidden="true" />
          <span>Bilder hinzufügen</span>
          <input type="file" accept="image/png,image/jpeg,image/gif,image/webp" multiple hidden @change="addFiles(b, $event)" />
        </label>
      </div>
    </div>

    <div class="draht-add-row">
      <span class="draht-add-label">Hinzufügen:</span>
      <button v-for="t in BLOCK_TYPES" :key="t" type="button" class="btn-secondary btn-sm" @click="addBlock(t)">
        <component :is="BLOCK_ICONS[t]" :size="14" aria-hidden="true" /> {{ BLOCK_LABELS[t] }}
      </button>
    </div>
    <p class="draht-hint">Im Text: **fett**, *kursiv*. Emojis einfach eintippen 🙂. Bei Listen steht jeder Punkt auf einer eigenen Zeile.</p>

    <ErrorAlert :error="error" />
    <div class="draht-form-actions">
      <button v-if="post" type="button" class="btn-remove-text" :disabled="busy" @click="emit('delete')">Beitrag löschen</button>
      <span class="draht-spacer" />
      <button type="button" class="btn-cancel" :disabled="busy" @click="emit('close')">Abbrechen</button>
      <button type="submit" class="btn-primary" :disabled="busy || !title.trim()">{{ busy ? progress || 'Speichern…' : 'Speichern' }}</button>
    </div>
  </form>
</template>

<script setup lang="ts">
import { onUnmounted, ref } from 'vue'
import { ArrowDown, ArrowUp, Bold, Heading, Images, ImagePlus, Italic, List, Pilcrow, Quote, X } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import CampPostImage from './CampPostImage.vue'
import type { CampPost, CampPostBlock } from '../../types'
import { useCamps } from '../../composables/useCamps'
import { formatApiError } from '../../composables/useApi'
import { validateProgramImageFile } from '../../utils/programImages'
import { postImageIds } from '../../utils/campPostText'

type BlockType = CampPostBlock['type']
interface EditImage { key: number; id?: string; file?: File; url?: string; name: string }
interface EditBlock { key: number; type: BlockType; text: string; images: EditImage[] }

const props = defineProps<{ campId: string; periodId: string; dayOffset: number; post?: CampPost }>()
const emit = defineEmits<{ close: []; saved: [postId: string]; delete: [] }>()

const BLOCK_TYPES: BlockType[] = ['paragraph', 'heading', 'list', 'quote', 'images']
const BLOCK_LABELS: Record<BlockType, string> = { paragraph: 'Text', heading: 'Zwischentitel', list: 'Liste', quote: 'Zitat', images: 'Bilder' }
const BLOCK_ICONS = { paragraph: Pilcrow, heading: Heading, list: List, quote: Quote, images: Images }
const PLACEHOLDERS: Record<string, string> = {
  paragraph: 'Was ist passiert?',
  quote: 'Zitat oder Funkspruch',
  list: '**Standort:** Insel Hü\n**Systemstatus:** stabil',
}

const { createResource, updateResource, uploadPostImage, deletePostImage } = useCamps()
let nextKey = 1
const title = ref(props.post?.title ?? '')
const blocks = ref<EditBlock[]>(
  props.post
    ? props.post.blocks.map((b) => ({
        key: nextKey++,
        type: b.type,
        text: b.type === 'list' ? b.items.join('\n') : b.type === 'images' ? '' : b.text,
        images: b.type === 'images'
          ? b.image_ids.map((id) => ({ key: nextKey++, id, name: props.post?.images.find((i) => i.id === id)?.filename ?? 'Bild' }))
          : [],
      }))
    : [
        { key: nextKey++, type: 'paragraph', text: '', images: [] },
        { key: nextKey++, type: 'images', text: '', images: [] },
      ],
)
const textareas = ref<(HTMLTextAreaElement | null)[]>([])
const busy = ref(false)
const progress = ref('')
const error = ref<string | null>(null)

function addBlock(type: BlockType) {
  blocks.value.push({ key: nextKey++, type, text: '', images: [] })
}
function removeBlock(i: number) {
  const [b] = blocks.value.splice(i, 1)
  b?.images.forEach((img) => img.url && URL.revokeObjectURL(img.url))
}
function move(i: number, dir: number) {
  const list = blocks.value
  const [b] = list.splice(i, 1)
  list.splice(i + dir, 0, b)
}
function wrap(i: number, mark: string) {
  const el = textareas.value[i]
  const b = blocks.value[i]
  if (!el || !b) return
  const { selectionStart: s, selectionEnd: e } = el
  const inner = b.text.slice(s, e) || 'Text'
  b.text = b.text.slice(0, s) + mark + inner + mark + b.text.slice(e)
  requestAnimationFrame(() => {
    el.focus()
    el.setSelectionRange(s + mark.length, s + mark.length + inner.length)
  })
}
function addFiles(b: EditBlock, e: Event) {
  const input = e.target as HTMLInputElement
  for (const file of Array.from(input.files ?? [])) {
    try {
      validateProgramImageFile(file)
      b.images.push({ key: nextKey++, file, url: URL.createObjectURL(file), name: file.name })
    } catch (err) {
      error.value = `${file.name}: ${(err as Error).message}`
    }
  }
  input.value = ''
}

function toBlocks(ids: Map<number, string>): CampPostBlock[] {
  const out: CampPostBlock[] = []
  for (const b of blocks.value) {
    if (b.type === 'images') {
      const imageIds = b.images.map((img) => img.id ?? ids.get(img.key)).filter((id): id is string => !!id)
      if (imageIds.length) out.push({ type: 'images', image_ids: imageIds })
    } else if (b.type === 'list') {
      const items = b.text.split('\n').map((x) => x.trim()).filter(Boolean)
      if (items.length) out.push({ type: 'list', items })
    } else if (b.text.trim()) {
      out.push({ type: b.type, text: b.text.trim() })
    }
  }
  return out
}

async function save() {
  if (!title.value.trim()) return
  busy.value = true
  error.value = null
  try {
    // 1. The post must exist before its images can be uploaded.
    let postId = props.post?.id
    if (!postId) {
      const created = await createResource<CampPost>('posts', {
        period_id: props.periodId,
        day_offset: props.dayOffset,
        title: title.value.trim(),
        blocks: toBlocks(new Map()),
      })
      postId = created.id
    }
    // 2. Upload new images.
    const uploaded = new Map<number, string>()
    const pending = blocks.value.flatMap((b) => b.images.filter((img) => img.file && !img.id))
    for (const [n, img] of pending.entries()) {
      progress.value = `Bild ${n + 1} von ${pending.length}…`
      const res = await uploadPostImage(postId, img.file!)
      uploaded.set(img.key, res.id)
    }
    progress.value = ''
    // 3. Save title and content with the final image ids.
    const finalBlocks = toBlocks(uploaded)
    await updateResource('posts', postId, { title: title.value.trim(), blocks: finalBlocks })
    // 4. Remove images that are no longer part of the post.
    const keep = new Set(postImageIds(finalBlocks))
    for (const img of props.post?.images ?? []) if (!keep.has(img.id)) await deletePostImage(img.id)
    emit('saved', postId)
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    busy.value = false
    progress.value = ''
  }
}

onUnmounted(() => {
  for (const b of blocks.value) for (const img of b.images) if (img.url) URL.revokeObjectURL(img.url)
})
</script>

<style scoped>
.draht-editor {
  display: flex;
  flex-direction: column;
  gap: 10px;
  padding: 14px 16px;
  margin-bottom: 14px;
  border: 1px solid var(--accent);
  border-radius: 10px;
  background: var(--bg-surface);
}
.draht-title-input {
  font-size: 1.05rem;
  font-weight: 700;
}
.draht-block {
  display: flex;
  flex-direction: column;
  gap: 4px;
  padding: 8px 10px;
  border: 1px dashed var(--border-strong);
  border-radius: 8px;
}
.draht-block-head {
  display: flex;
  align-items: center;
  gap: 4px;
}
.draht-block-type {
  margin-right: 6px;
  color: var(--text-muted);
  font-size: 0.75rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.04em;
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
.draht-heading-input {
  font-weight: 700;
  text-transform: uppercase;
}
.draht-block textarea {
  width: 100%;
  resize: vertical;
}
.draht-gallery {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(120px, 1fr));
  gap: 8px;
}
.draht-thumb {
  position: relative;
  margin: 0;
  aspect-ratio: 4 / 3;
}
.draht-thumb img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  border-radius: 8px;
}
.draht-thumb-remove {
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
.draht-add-images {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 4px;
  aspect-ratio: 4 / 3;
  border: 2px dashed var(--border-strong);
  border-radius: 8px;
  color: var(--text-secondary);
  font-size: 0.8rem;
  cursor: pointer;
}
.draht-add-images:hover {
  border-color: var(--accent);
  color: var(--accent);
}
.draht-add-row {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}
.draht-add-label {
  color: var(--text-muted);
  font-size: 0.85rem;
}
.btn-sm {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 4px 10px;
  font-size: 0.82rem;
}
.draht-hint {
  margin: 0;
  color: var(--text-muted);
  font-size: 0.8rem;
}
.draht-form-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.btn-remove-text {
  border: none;
  background: none;
  color: var(--danger, #c62828);
  font-size: 0.85rem;
  cursor: pointer;
}
</style>
