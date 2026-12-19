<template>
  <section class="feature-toggles" aria-labelledby="feature-toggles-title">
    <header>
      <h2 id="feature-toggles-title">Funktionen</h2>
      <p class="feature-toggles__desc">
        Schalte Funktionen für alle Benutzer ein oder aus. Ausgeschaltete Funktionen verschwinden aus der Oberfläche
        und der Server lehnt ihre Anfragen ab. Gespeicherte Daten bleiben erhalten.
      </p>
    </header>

    <ul class="feature-toggles__list">
      <li v-for="id in FEATURE_IDS" :key="id" class="feature-toggles__item">
        <label class="feature-toggles__label">
          <input
            v-model="draft[id]"
            type="checkbox"
            :disabled="saving"
            :data-testid="`feature-${id}`"
          />
          <span>
            <strong>{{ FEATURE_INFO[id].title }}</strong>
            <span class="feature-toggles__state">{{ draft[id] ? 'Eingeschaltet' : 'Ausgeschaltet' }}</span>
            <span class="feature-toggles__hint">{{ FEATURE_INFO[id].hint }}</span>
          </span>
        </label>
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
import { FEATURE_INFO, saveFeatureFlags } from '../composables/useFeatures'
import { config, FEATURE_IDS, type FeatureFlags } from '../config'

const draft = reactive<FeatureFlags>({ ...config.FEATURES })
const saving = ref(false)
const error = ref<string | null>(null)
const success = ref('')

const changes = computed<Partial<FeatureFlags>>(() => {
  const out: Partial<FeatureFlags> = {}
  for (const id of FEATURE_IDS) {
    if (draft[id] !== config.FEATURES[id]) out[id] = draft[id]
  }
  return out
})
const dirty = computed(() => Object.keys(changes.value).length > 0)

function reset() {
  Object.assign(draft, config.FEATURES)
  error.value = null
}

// Another admin's change arrives live; take it over unless the switch was edited here.
let lastSeen: FeatureFlags = { ...config.FEATURES }
watch(
  () => ({ ...config.FEATURES }),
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
  align-items: flex-start;
  gap: 10px;
  min-height: 40px;
  cursor: pointer;
  color: var(--text-primary);
}
.feature-toggles__label input {
  margin-top: 3px;
  width: 18px;
  height: 18px;
  flex-shrink: 0;
}
.feature-toggles__state {
  margin-left: 8px;
  font-size: 0.78rem;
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
