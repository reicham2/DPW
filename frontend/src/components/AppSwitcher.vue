<template>
  <div ref="root" class="app-switcher" :data-tour="switchable ? 'app-switcher' : undefined">
    <router-link :to="inCamp ? '/camp' : '/'" class="app-switcher-title">{{ inCamp ? 'Lager' : 'DPWeb' }}</router-link>
    <button
      v-if="switchable"
      type="button"
      class="app-switcher-toggle"
      :aria-expanded="open"
      aria-haspopup="menu"
      aria-label="Bereich wechseln"
      title="Zwischen DPWeb und Lager wechseln"
      @click="open = !open"
    >
      <ChevronDown :size="18" aria-hidden="true" class="app-switcher-caret" :class="{ 'app-switcher-caret--open': open }" />
    </button>
    <div v-if="open && switchable" class="app-switcher-menu" role="menu">
      <button
        v-for="item in items"
        :key="item.key"
        type="button"
        role="menuitem"
        class="app-switcher-item"
        :class="{ 'app-switcher-item--active': item.active }"
        :data-testid="`app-switcher-${item.key}`"
        @click="go(item.target)"
      >
        <span>{{ item.title }}</span>
        <Check v-if="item.active" :size="15" aria-hidden="true" />
      </button>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import { Check, ChevronDown } from 'lucide-vue-next'
import { CAMP_BASE_PATH, isCampPath } from '../utils/campRoutes'

/** Title «DPWeb» or «Lager»; the arrow next to it switches between the two areas. */
const props = defineProps<{ switchable: boolean }>()

const route = useRoute()
const router = useRouter()
const open = ref(false)
const root = ref<HTMLElement | null>(null)

const inCamp = computed(() => isCampPath(route.path))

const items = computed(() => [
  { key: 'dpw', title: 'DPWeb', target: '/', active: !inCamp.value },
  { key: 'camp', title: 'Lager', target: CAMP_BASE_PATH, active: inCamp.value },
])

function go(target: string) {
  open.value = false
  if (props.switchable) void router.push(target)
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
  display: inline-flex;
  align-items: center;
  gap: 2px;
  margin-left: 10px;
}
.app-switcher-title {
  font-size: 1.15rem;
  font-weight: 700;
  color: var(--text-primary);
  letter-spacing: -0.01em;
  text-decoration: none;
}
.app-switcher-toggle {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 28px;
  height: 28px;
  padding: 0;
  border: none;
  border-radius: 6px;
  background: none;
  color: var(--text-secondary);
  cursor: pointer;
}
.app-switcher-toggle:hover {
  background: var(--dropdown-hover);
  color: var(--text-primary);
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
  min-width: 160px;
  padding: 6px;
  background: var(--dropdown-bg);
  border: 1px solid var(--dropdown-border);
  border-radius: 10px;
  box-shadow: var(--dropdown-shadow);
}
.app-switcher-item {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  width: 100%;
  padding: 8px 10px;
  border: none;
  border-radius: 8px;
  background: none;
  color: var(--text-primary);
  font-size: 0.95rem;
  font-weight: 600;
  text-align: left;
  cursor: pointer;
}
.app-switcher-item:hover {
  background: var(--dropdown-hover);
}
.app-switcher-item--active {
  color: var(--accent);
}
@media (max-width: 640px) {
  .app-switcher {
    margin-left: 6px;
  }
  .app-switcher-title {
    font-size: 1rem;
  }
}
</style>
