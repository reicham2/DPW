<template>
  <div class="img-picker" :class="{ 'img-picker--square': square }">
    <figure v-for="(img, j) in modelValue" :key="img.key" class="img-picker-thumb">
      <img v-if="img.url" :src="img.url" :alt="img.name" />
      <CampPostImage v-else-if="img.id" :camp-id="campId" :image-id="img.id" :alt="img.name" />
      <span v-if="numbered" class="img-picker-num">{{ j + 1 }}</span>
      <div class="img-picker-tools">
        <button type="button" :disabled="j === 0" aria-label="Bild nach vorne" title="Nach vorne" @click="move(j, -1)"><ChevronLeft :size="14" aria-hidden="true" /></button>
        <button type="button" :disabled="j === modelValue.length - 1" aria-label="Bild nach hinten" title="Nach hinten" @click="move(j, 1)"><ChevronRight :size="14" aria-hidden="true" /></button>
        <button type="button" aria-label="Bild entfernen" title="Entfernen" @click="remove(j)"><X :size="14" aria-hidden="true" /></button>
      </div>
    </figure>
    <label v-if="!max || modelValue.length < max" class="img-picker-add">
      <ImagePlus :size="20" aria-hidden="true" />
      <span>Bilder hinzufügen</span>
      <small v-if="max">{{ modelValue.length }} / {{ max }}</small>
      <input type="file" :accept="PROGRAM_IMAGE_ACCEPT" multiple hidden :aria-label="label" @change="addFiles" />
    </label>
  </div>
</template>

<script setup lang="ts">
import { ChevronLeft, ChevronRight, ImagePlus, X } from 'lucide-vue-next'
import CampPostImage from './CampPostImage.vue'
import { PROGRAM_IMAGE_ACCEPT, validateProgramImageFile } from '../../utils/programImages'
import { campEditKey, type CampEditImage } from '../../composables/useCampPostSave'

/** Picks, orders and removes images of a Lagerdraht gallery or Instagram post. */
const props = defineProps<{ campId: string; modelValue: CampEditImage[]; label: string; max?: number; square?: boolean; numbered?: boolean }>()
const emit = defineEmits<{ 'update:modelValue': [value: CampEditImage[]]; error: [message: string] }>()

function addFiles(e: Event) {
  const input = e.target as HTMLInputElement
  const next = [...props.modelValue]
  for (const file of Array.from(input.files ?? [])) {
    if (props.max && next.length >= props.max) {
      emit('error', `Höchstens ${props.max} Bilder.`)
      break
    }
    try {
      validateProgramImageFile(file)
      next.push({ key: campEditKey(), file, url: URL.createObjectURL(file), name: file.name })
    } catch (err) {
      emit('error', `${file.name}: ${(err as Error).message}`)
    }
  }
  input.value = ''
  emit('update:modelValue', next)
}
function move(j: number, dir: number) {
  const next = [...props.modelValue]
  const [img] = next.splice(j, 1)
  next.splice(j + dir, 0, img)
  emit('update:modelValue', next)
}
function remove(j: number) {
  const next = [...props.modelValue]
  const [img] = next.splice(j, 1)
  if (img?.url) URL.revokeObjectURL(img.url)
  emit('update:modelValue', next)
}
</script>

<style scoped>
.img-picker {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(120px, 1fr));
  gap: 8px;
}
.img-picker-thumb,
.img-picker-add {
  position: relative;
  margin: 0;
  aspect-ratio: 4 / 3;
}
.img-picker--square .img-picker-thumb,
.img-picker--square .img-picker-add {
  aspect-ratio: 1;
}
.img-picker-thumb img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  border-radius: 8px;
}
.img-picker-num {
  position: absolute;
  top: 4px;
  left: 4px;
  min-width: 20px;
  padding: 1px 6px;
  border-radius: 999px;
  background: rgba(0, 0, 0, 0.65);
  color: #fff;
  font-size: 0.72rem;
  text-align: center;
}
.img-picker-tools {
  position: absolute;
  right: 4px;
  bottom: 4px;
  display: flex;
  gap: 2px;
  opacity: 0.9;
}
.img-picker-tools button {
  display: flex;
  padding: 4px;
  border: none;
  border-radius: 50%;
  background: rgba(0, 0, 0, 0.65);
  color: #fff;
  cursor: pointer;
}
.img-picker-tools button:disabled {
  opacity: 0.35;
  cursor: default;
}
.img-picker-add {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 2px;
  border: 1px dashed var(--accent);
  border-radius: 8px;
  color: var(--accent);
  font-size: 0.82rem;
  font-weight: 600;
  cursor: pointer;
}
.img-picker-add small {
  color: var(--text-muted);
  font-weight: 400;
}
.img-picker-add:hover {
  background: var(--accent-bg);
}
</style>
