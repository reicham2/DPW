<template>
  <div ref="root" class="app-switcher">
    <button
      type="button"
      class="app-switcher-btn"
      data-tour="app-switcher"
      :aria-expanded="open"
      aria-haspopup="menu"
      aria-label="Bereich wechseln"
      title="Zwischen Aktivitäten und Lagerplanung wechseln"
      @click="open = !open"
    >
      <component :is="inCamp ? Tent : CalendarDays" :size="15" aria-hidden="true" />
      <span class="app-switcher-label">{{ inCamp ? 'Lager' : 'Aktivitäten' }}</span>
      <ChevronDown :size="14" aria-hidden="true" class="app-switcher-caret" :class="{ 'app-switcher-caret--open': open }" />
    </button>
    <div v-if="open" class="app-switcher-menu" role="menu">
      <button
        v-for="item in items"
        :key="item.key"
        type="button"
        role="menuitem"
        class="app-switcher-item"
        :class="{ 'app-switcher-item--active': item.active }"
        @click="go(item.target)"
      >
        <component :is="item.icon" :size="16" aria-hidden="true" />
        <span>
          <strong>{{ item.title }}</strong>
          <small>{{ item.desc }}</small>
        </span>
        <Check v-if="item.active" :size="15" aria-hidden="true" class="app-switcher-check" />
      </button>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import { CalendarDays, Check, ChevronDown, Tent } from 'lucide-vue-next'
import { appTargets, isCampHost, isCampPath } from '../utils/campHost'

const route = useRoute()
const router = useRouter()
const open = ref(false)
const root = ref<HTMLElement | null>(null)

const inCamp = computed(() => isCampHost(window.location.hostname) || isCampPath(route.path))
const targets = computed(() => appTargets(window.location))

const items = computed(() => [
  { key: 'dpw', title: 'DPWeb', desc: 'Aktivitäten planen', icon: CalendarDays, target: targets.value.dpw, active: !inCamp.value },
  { key: 'camp', title: 'Camp', desc: 'Lager planen (wie eCamp)', icon: Tent, target: targets.value.camp, active: inCamp.value },
])

function go(target: string) {
  open.value = false
  if (/^https?:\/\//.test(target)) window.location.href = target
  else void router.push(target)
}

function onDocClick(e: MouseEvent) {
  if (root.value && !root.value.contains(e.target as Node)) open.value = false
}
function onKey(e: KeyboardEvent) {
  if (e.key === 'Escape') open.value = false
}
onMounted(() => {
  document.addEventListener('click', onDocClick)
  document.addEventListener('keydown', onKey)
})
onUnmounted(() => {
  document.removeEventListener('click', onDocClick)
  document.removeEventListener('keydown', onKey)
})
</script>

<style scoped>
.app-switcher {
  position: relative;
  margin-left: 10px;
}
.app-switcher-btn {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 6px 10px;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-surface);
  color: var(--text-secondary);
  font-size: 0.85rem;
  font-weight: 600;
  cursor: pointer;
}
.app-switcher-btn:hover {
  border-color: var(--accent);
  color: var(--accent);
}
.app-switcher-caret {
  transition: transform 0.15s;
}
.app-switcher-caret--open {
  transform: rotate(180deg);
}
.app-switcher-menu {
  position: absolute;
  top: calc(100% + 6px);
  left: 0;
  z-index: 200;
  min-width: 240px;
  padding: 6px;
  background: var(--dropdown-bg);
  border: 1px solid var(--dropdown-border);
  border-radius: 10px;
  box-shadow: var(--dropdown-shadow);
}
.app-switcher-item {
  display: flex;
  align-items: center;
  gap: 10px;
  width: 100%;
  padding: 8px 10px;
  border: none;
  border-radius: 8px;
  background: none;
  color: var(--text-primary);
  text-align: left;
  cursor: pointer;
}
.app-switcher-item:hover {
  background: var(--dropdown-hover);
}
.app-switcher-item--active {
  color: var(--accent);
}
.app-switcher-item span {
  display: flex;
  flex-direction: column;
  flex: 1;
}
.app-switcher-item small {
  color: var(--text-muted);
  font-size: 0.78rem;
}
@media (max-width: 640px) {
  .app-switcher-label {
    display: none;
  }
}
</style>
