<template>
  <img v-if="url" :src="url" :alt="alt" class="post-img" loading="lazy" />
  <span v-else-if="failed" class="post-img post-img--failed">Bild nicht verfügbar</span>
  <span v-else class="post-img post-img--loading" aria-label="Bild lädt" />
</template>

<script setup lang="ts">
import { onUnmounted, ref, watch } from 'vue'
import { apiFetch } from '../../composables/useApi'

/** Loads a Lagerbericht image with the user's login (img src cannot send it). */
const props = defineProps<{ campId: string; imageId: string; alt: string }>()

const url = ref('')
const failed = ref(false)

watch(
  () => [props.campId, props.imageId],
  async ([campId, imageId]) => {
    if (url.value) URL.revokeObjectURL(url.value)
    url.value = ''
    failed.value = false
    try {
      const res = await apiFetch(`/api/camps/${encodeURIComponent(campId)}/post-images/${encodeURIComponent(imageId)}`)
      if (!res.ok) throw new Error(String(res.status))
      const blob = await res.blob()
      if (props.imageId === imageId) url.value = URL.createObjectURL(blob)
    } catch {
      failed.value = true
    }
  },
  { immediate: true },
)

onUnmounted(() => {
  if (url.value) URL.revokeObjectURL(url.value)
})
</script>

<style scoped>
.post-img {
  display: block;
  width: 100%;
  height: 100%;
  object-fit: cover;
  border-radius: 8px;
  background: var(--bg-muted, #eef2f7);
}
.post-img--failed {
  display: flex;
  align-items: center;
  justify-content: center;
  color: var(--text-muted);
  font-size: 0.78rem;
}
</style>
