<template>
  <div ref="wrapRef" class="help-menu" data-tour="nav-help">
    <button
      type="button"
      class="help-menu__toggle"
      title="Hilfe"
      aria-label="Hilfe"
      aria-haspopup="menu"
      :aria-expanded="open"
      @click="toggle"
    >
      <CircleHelp :size="20" aria-hidden="true" />
    </button>
    <div v-if="open" class="help-menu__dropdown" role="menu">
      <a
        class="help-menu__item"
        role="menuitem"
        href="https://github.com/reicham2/DPW/wiki/Erste-Schritte"
        target="_blank"
        rel="noopener noreferrer"
        @click="open = false"
      >
        <BookOpen :size="16" aria-hidden="true" />
        Anleitung im Wiki
      </a>
      <template v-if="user">
      <div class="help-menu__divider" />
      <button type="button" class="help-menu__item" role="menuitem" @click="start(null)">
        <Compass :size="16" aria-hidden="true" />
        Einführungstour starten
      </button>
      <template v-if="chapters.length">
        <span class="help-menu__label">Einzelnes Kapitel</span>
        <button
          v-for="chapter in chapters"
          :key="chapter.id"
          type="button"
          class="help-menu__item help-menu__item--sub"
          role="menuitem"
          :title="chapter.description"
          @click="start(chapter.id)"
        >
          {{ chapter.title }}
        </button>
      </template>
      </template>
    </div>
  </div>
</template>

<script setup lang="ts">
import { onMounted, onUnmounted, ref } from 'vue'
import { BookOpen, CircleHelp, Compass } from 'lucide-vue-next'
import { user } from '../composables/useAuth'
import { config } from '../config'
import { useOnboarding } from '../composables/useOnboarding'
import { usePermissions } from '../composables/usePermissions'

const { startTour } = useOnboarding()
const { myPermissions, readableDepts, writableDepts } = usePermissions()

const open = ref(false)
const wrapRef = ref<HTMLElement | null>(null)
const chapters = ref<{ id: string; title: string; description: string }[]>([])

// The chapter list comes from the tour definitions, which are only loaded
// (dynamic import) when someone opens this menu.
async function loadChapters() {
  try {
    const { buildTourChapters } = await import('../utils/onboardingSteps')
    chapters.value = buildTourChapters({
      permissions: myPermissions.value,
      readableDeptCount: readableDepts(user.value?.department).length,
      writableDeptCount: writableDepts(user.value?.department).length,
      wpPublishingEnabled: !!config.WP_PUBLISHING_ENABLED,
      publicBaseUrlConfigured: !!(config.PUBLIC_BASE_URL || '').trim(),
      isMobile: window.innerWidth < 768,
      sampleActivityId: null,
      features: { ...config.FEATURES },
    }).map(({ id, title, description }) => ({ id, title, description }))
  } catch {
    chapters.value = []
  }
}

function toggle() {
  open.value = !open.value
  if (open.value && user.value) void loadChapters()
}

function start(chapterId: string | null) {
  open.value = false
  startTour(chapterId)
}

function onDocumentClick(e: MouseEvent) {
  if (open.value && wrapRef.value && !wrapRef.value.contains(e.target as Node)) open.value = false
}
function onKeydown(e: KeyboardEvent) {
  if (open.value && e.key === 'Escape') open.value = false
}

onMounted(() => {
  document.addEventListener('click', onDocumentClick)
  document.addEventListener('keydown', onKeydown)
})
onUnmounted(() => {
  document.removeEventListener('click', onDocumentClick)
  document.removeEventListener('keydown', onKeydown)
})
</script>

<style scoped>
.help-menu {
  position: relative;
  display: inline-flex;
}
.help-menu__toggle {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  padding: 4px;
  border: none;
  border-radius: 50%;
  background: none;
  color: var(--text-muted);
  cursor: pointer;
  transition: color 0.15s;
}
.help-menu__toggle:hover,
.help-menu__toggle[aria-expanded='true'] {
  color: var(--accent);
}
.help-menu__dropdown {
  position: absolute;
  top: calc(100% + 8px);
  right: 0;
  z-index: 1000;
  min-width: 240px;
  max-height: calc(100vh - 80px);
  overflow-y: auto;
  padding: 6px;
  background: var(--card-bg);
  border: 1px solid var(--border);
  border-radius: 12px;
  box-shadow: var(--shadow-lg);
  display: flex;
  flex-direction: column;
}
.help-menu__item {
  display: flex;
  align-items: center;
  gap: 8px;
  width: 100%;
  padding: 8px 10px;
  border: none;
  border-radius: 8px;
  background: none;
  color: var(--text-primary);
  font: inherit;
  font-size: 0.9rem;
  text-align: left;
  text-decoration: none;
  cursor: pointer;
}
.help-menu__item:hover {
  background: var(--bg-hover);
}
.help-menu__item--sub {
  padding-left: 34px;
  font-size: 0.85rem;
  color: var(--text-secondary);
}
.help-menu__label {
  padding: 8px 10px 2px 34px;
  font-size: 0.75rem;
  color: var(--text-muted);
}
.help-menu__divider {
  height: 1px;
  margin: 4px 0;
  background: var(--border);
}
</style>
