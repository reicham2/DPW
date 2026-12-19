<template>
  <section class="feature-toggles" aria-labelledby="feature-toggles-title">
    <header>
      <h2 id="feature-toggles-title">Funktionen</h2>
      <p class="feature-toggles__desc">
        Gib Funktionen für alle frei, nur für Admins (zum Ausprobieren) oder schalte sie aus. Wer eine Funktion nicht
        nutzen darf, sieht sie nicht, und der Server lehnt ihre Anfragen ab. Gespeicherte Daten bleiben erhalten.
      </p>
    </header>

    <ul class="feature-toggles__list">
      <li v-for="id in FEATURE_IDS" :key="id" class="feature-toggles__item">
        <div class="feature-toggles__label">
          <span>
            <strong :id="`feature-title-${id}`">{{ FEATURE_INFO[id].title }}</strong>
            <span class="feature-toggles__hint">{{ FEATURE_INFO[id].hint }}</span>
          </span>
          <select
            v-model="draft[id]"
            class="feature-toggles__mode"
            :class="`feature-toggles__mode--${draft[id]}`"
            :disabled="saving"
            :aria-labelledby="`feature-title-${id}`"
            :data-testid="`feature-${id}`"
          >
            <option value="all">Für alle</option>
            <option v-if="!ADMIN_ONLY_UNSUPPORTED.includes(id)" value="admin">Nur Admins</option>
            <option value="off">Aus</option>
          </select>
        </div>
      </li>
    </ul>

    <ErrorAlert :error="error" />
    <p v-if="success" class="feature-toggles__success" role="status">{{ success }}</p>

    <div class="feature-toggles__actions">
      <button type="button" class="btn-secondary" :disabled="saving || !dirty" @click="reset">
        Änderungen verwerfen
      </button>
      <button type="button" class="btn-primary" :disabled="saving || !dirty" @click="save">
        {{ saving ? 'Speichern…' : 'Speichern' }}
      </button>
    </div>
  </section>
</template>

<script setup lang="ts">
import { computed, reactive, ref, watch } from 'vue'
import ErrorAlert from './ErrorAlert.vue'
import { formatApiError } from '../composables/useApi'
import { ADMIN_ONLY_UNSUPPORTED, FEATURE_INFO, saveFeatureFlags } from '../composables/useFeatures'
import { config, FEATURE_IDS, type FeatureFlags, type FeatureId, type FeatureMode } from '../config'

type Choice = 'all' | 'admin' | 'off'
type Draft = Record<FeatureId, Choice>
const toChoice = (m: FeatureMode): Choice => (m === 'admin' ? 'admin' : m === false ? 'off' : 'all')
const toMode = (c: Choice): FeatureMode => (c === 'admin' ? 'admin' : c === 'all')
const current = (): Draft => Object.fromEntries(FEATURE_IDS.map((id) => [id, toChoice(config.FEATURES[id])])) as Draft

const draft = reactive<Draft>(current())
const saving = ref(false)
const error = ref<string | null>(null)
const success = ref('')

const changes = computed<Partial<FeatureFlags>>(() => {
  const out: Partial<FeatureFlags> = {}
  for (const id of FEATURE_IDS) {
    if (draft[id] !== toChoice(config.FEATURES[id])) out[id] = toMode(draft[id])
  }
  return out
})
const dirty = computed(() => Object.keys(changes.value).length > 0)

function reset() {
  Object.assign(draft, current())
  error.value = null
}

// Another admin's change arrives live; take it over unless the switch was edited here.
let lastSeen: Draft = current()
watch(
  () => current(),
  (next) => {
    for (const id of FEATURE_IDS) {
      if (draft[id] === lastSeen[id]) draft[id] = next[id]
    }
    lastSeen = next
  },
)

async function save() {
  if (!dirty.value || saving.value) return
  saving.value = true
  error.value = null
  success.value = ''
  try {
    await saveFeatureFlags(changes.value)
    reset()
    success.value = 'Gespeichert.'
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    saving.value = false
  }
}
</script>

<style scoped>
.feature-toggles {
  display: flex;
  flex-direction: column;
  gap: 12px;
}
.feature-toggles h2 {
  margin: 0;
}
.feature-toggles__desc {
  margin: 4px 0 0;
  font-size: 0.85rem;
  color: var(--text-muted);
  max-width: 640px;
}
.feature-toggles__list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 8px;
}
.feature-toggles__item {
  border: 1px solid var(--border);
  border-radius: 10px;
  background: var(--bg-elevated);
  padding: 10px 12px;
}
.feature-toggles__label {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  min-height: 40px;
  color: var(--text-primary);
}
.feature-toggles__mode {
  flex-shrink: 0;
  min-width: 132px;
  padding: 6px 8px;
  border: 1px solid var(--border-strong);
  border-radius: 8px;
  background: var(--bg-surface);
  color: var(--text-primary);
  font-size: 0.85rem;
  font-weight: 600;
}
.feature-toggles__mode--admin {
  border-color: var(--warning-color, #b45309);
  color: var(--warning-color, #b45309);
}
.feature-toggles__mode--off {
  color: var(--text-muted);
}
.feature-toggles__hint {
  display: block;
  margin-top: 2px;
  font-size: 0.85rem;
  color: var(--text-secondary);
}
.feature-toggles__success {
  margin: 0;
  padding: 8px 10px;
  border-radius: 8px;
  background: var(--success-bg);
  color: var(--success-color);
  font-size: 0.85rem;
}
.feature-toggles__actions {
  display: flex;
  justify-content: flex-end;
  gap: 8px;
  flex-wrap: wrap;
}
</style>
