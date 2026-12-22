<template>
  <div class="insta-card">
    <div class="insta-head">
      <span class="insta-avatar">{{ account.slice(0, 1).toUpperCase() }}</span>
      <strong>{{ account }}</strong>
    </div>
    <div class="insta-media">
      <template v-if="current">
        <img v-if="current.url" :src="current.url" :alt="current.name" />
        <CampPostImage v-else-if="current.id" :camp-id="campId" :image-id="current.id" :alt="current.name" />
      </template>
      <span v-else class="insta-empty"><ImageIcon :size="28" aria-hidden="true" /> Noch keine Bilder</span>
      <template v-if="images.length > 1">
        <button type="button" class="insta-nav insta-prev" aria-label="Vorheriges Bild" :disabled="index === 0" @click="index--"><ChevronLeft :size="18" aria-hidden="true" /></button>
        <button type="button" class="insta-nav insta-next" aria-label="Nächstes Bild" :disabled="index >= images.length - 1" @click="index++"><ChevronRight :size="18" aria-hidden="true" /></button>
        <span class="insta-count">{{ index + 1 }}/{{ images.length }}</span>
      </template>
    </div>
    <div v-if="images.length > 1" class="insta-dots" aria-hidden="true">
      <span v-for="(img, i) in images" :key="img.key" :class="{ 'insta-dot--on': i === index }" />
    </div>
    <!-- formatCaption escapes everything; it only adds <br> and tag spans -->
    <p class="insta-caption"><strong>{{ account }}</strong> <span v-html="formatCaption(caption)" /></p>
  </div>
</template>

<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { ChevronLeft, ChevronRight, Image as ImageIcon } from 'lucide-vue-next'
import CampPostImage from './CampPostImage.vue'
import type { CampEditImage } from '../../composables/useCampPostSave'
import { formatCaption } from '../../utils/campPostText'

/** Shows an Instagram post the way it will look in the feed (square crop). */
const props = defineProps<{ campId: string; images: CampEditImage[]; caption: string; account: string }>()

const index = ref(0)
const current = computed(() => props.images[index.value])
watch(() => props.images.length, (n) => {
  if (index.value >= n) index.value = Math.max(0, n - 1)
})
</script>

<style scoped>
.insta-card {
  width: 100%;
  max-width: 360px;
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-surface);
  overflow: hidden;
}
.insta-head {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 8px 10px;
  font-size: 0.85rem;
}
.insta-avatar {
  display: flex;
  align-items: center;
  justify-content: center;
  width: 28px;
  height: 28px;
  border-radius: 50%;
  background: linear-gradient(45deg, #f58529, #dd2a7b, #8134af);
  color: #fff;
  font-size: 0.8rem;
  font-weight: 700;
}
.insta-media {
  position: relative;
  aspect-ratio: 1;
  background: var(--bg-muted, #eef2f7);
}
.insta-media img,
.insta-media :deep(.post-img) {
  width: 100%;
  height: 100%;
  object-fit: cover;
  border-radius: 0;
}
.insta-empty {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 6px;
  height: 100%;
  color: var(--text-muted);
  font-size: 0.85rem;
}
.insta-nav {
  position: absolute;
  top: 50%;
  display: flex;
  padding: 4px;
  border: none;
  border-radius: 50%;
  background: rgba(255, 255, 255, 0.85);
  color: #222;
  transform: translateY(-50%);
  cursor: pointer;
}
.insta-nav:disabled {
  display: none;
}
.insta-prev {
  left: 8px;
}
.insta-next {
  right: 8px;
}
.insta-count {
  position: absolute;
  top: 8px;
  right: 8px;
  padding: 2px 8px;
  border-radius: 999px;
  background: rgba(0, 0, 0, 0.6);
  color: #fff;
  font-size: 0.75rem;
}
.insta-dots {
  display: flex;
  justify-content: center;
  gap: 4px;
  padding-top: 8px;
}
.insta-dots span {
  width: 6px;
  height: 6px;
  border-radius: 50%;
  background: var(--border-strong);
}
.insta-dots .insta-dot--on {
  background: var(--accent);
}
.insta-caption {
  margin: 0;
  padding: 8px 12px 12px;
  font-size: 0.87rem;
  line-height: 1.45;
  white-space: normal;
  overflow-wrap: anywhere;
}
.insta-caption :deep(.insta-tag) {
  color: #00376b;
}
:global([data-theme='dark']) .insta-caption :deep(.insta-tag) {
  color: #e0f1ff;
}
</style>
