<template>
  <form class="insta-editor" @submit.prevent="save">
    <div class="insta-editor-form">
      <div class="form-group">
        <label>Bilder <small class="insta-hint">(max. {{ INSTAGRAM_IMAGES_MAX }}, Reihenfolge wie im Karussell)</small></label>
        <CampImagePicker
          v-model="images"
          :camp-id="campId"
          label="Bilder für Instagram hinzufügen"
          :max="INSTAGRAM_IMAGES_MAX"
          square
          numbered
          @error="error = $event"
        />
      </div>
      <div class="form-group">
        <label for="insta-caption">Caption</label>
        <textarea
          id="insta-caption"
          v-model="caption"
          rows="7"
          placeholder="Was ist heute passiert? 🏕️&#10;&#10;#pfadi #sommerlager"
        />
        <p class="insta-stats" :class="{ 'insta-stats--over': tooLong }">
          {{ stats.chars }} / {{ CAPTION_MAX }} Zeichen · {{ stats.hashtags }} / {{ HASHTAG_MAX }} Hashtags
        </p>
      </div>
      <ErrorAlert :error="error" />
      <div class="draht-form-actions">
        <button v-if="post" type="button" class="btn-remove-text" :disabled="busy" @click="emit('delete')">Post löschen</button>
        <span class="draht-spacer" />
        <button type="button" class="btn-cancel" :disabled="busy" @click="emit('close')">Abbrechen</button>
        <button type="submit" class="btn-primary" :disabled="busy || tooLong || (!images.length && !caption.trim())">
          {{ busy ? progress || 'Speichern…' : 'Speichern' }}
        </button>
      </div>
    </div>
    <div class="insta-editor-preview">
      <p class="insta-hint">Vorschau</p>
      <CampInstaPreview :camp-id="campId" :images="images" :caption="caption" :account="account" />
    </div>
  </form>
</template>

<script setup lang="ts">
import { computed, onUnmounted, ref } from 'vue'
import ErrorAlert from '../ErrorAlert.vue'
import CampImagePicker from './CampImagePicker.vue'
import CampInstaPreview from './CampInstaPreview.vue'
import type { CampPost, CampPostBlock } from '../../types'
import { formatApiError } from '../../composables/useApi'
import { campEditImages, releaseEditImages, useCampPostSave, type CampEditImage } from '../../composables/useCampPostSave'
import { CAPTION_MAX, HASHTAG_MAX, INSTAGRAM_IMAGES_MAX, captionStats, postCaption, postImageIds } from '../../utils/campPostText'

/** Editor for an extra Instagram post of a day: carousel images and caption. */
const props = defineProps<{ campId: string; periodId: string; dayOffset: number; account: string; post?: CampPost }>()
const emit = defineEmits<{ close: []; saved: [postId: string]; delete: [] }>()

const { save: savePost, progress } = useCampPostSave()
const images = ref<CampEditImage[]>(props.post ? campEditImages(props.post, postImageIds(props.post.blocks)) : [])
const caption = ref(props.post ? postCaption(props.post) : '')
const busy = ref(false)
const error = ref<string | null>(null)
const stats = computed(() => captionStats(caption.value))
const tooLong = computed(() => stats.value.chars > CAPTION_MAX || stats.value.hashtags > HASHTAG_MAX)

async function save() {
  busy.value = true
  error.value = null
  try {
    const postId = await savePost({
      post: props.post,
      kind: 'instagram',
      periodId: props.periodId,
      dayOffset: props.dayOffset,
      title: '',
      images: images.value,
      blocks: (idOf) => {
        const out: CampPostBlock[] = []
        const ids = images.value.map(idOf).filter((id): id is string => !!id)
        if (ids.length) out.push({ type: 'images', image_ids: ids })
        if (caption.value.trim()) out.push({ type: 'paragraph', text: caption.value.trim() })
        return out
      },
    })
    emit('saved', postId)
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    busy.value = false
  }
}

onUnmounted(() => releaseEditImages(images.value))
</script>

<style scoped>
.insta-editor {
  display: grid;
  grid-template-columns: minmax(0, 1fr) 300px;
  gap: 18px;
  padding: 16px 18px;
  margin-bottom: 14px;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-elevated);
}
@media (max-width: 760px) {
  .insta-editor {
    grid-template-columns: 1fr;
  }
}
.insta-editor textarea {
  resize: vertical;
}
.insta-hint {
  margin: 0 0 6px;
  color: var(--text-muted);
  font-size: 0.8rem;
  font-weight: 400;
}
.insta-stats {
  margin: 4px 0 0;
  color: var(--text-muted);
  font-size: 0.8rem;
  text-align: right;
}
.insta-stats--over {
  color: var(--danger, #c62828);
  font-weight: 600;
}
.draht-form-actions {
  display: flex;
  align-items: center;
  gap: 8px;
  flex-wrap: wrap;
}
.draht-spacer {
  flex: 1;
}
.btn-remove-text {
  border: none;
  background: none;
  color: var(--danger, #c62828);
  font-size: 0.85rem;
  cursor: pointer;
}
</style>
