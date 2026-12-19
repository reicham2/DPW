<template>
  <header class="header">
    <h1>Meine Lager</h1>
    <div class="header-right">
      <button class="btn-primary" type="button" data-tour="camp-create" @click="openCreate">
        <Plus :size="16" aria-hidden="true" />
        Lager erstellen
      </button>
    </div>
  </header>
  <p class="camp-intro">Plane Lager wie in eCamp: Lagerabschnitte, Grobprogramm (Picasso), Blöcke mit Programm, Team und Material.</p>

  <ErrorAlert :error="error" />
  <p v-if="campsLoading && !camps.length" class="empty">Lädt…</p>
  <div v-else-if="!camps.length" class="empty">
    Noch keine Lager. Erstelle dein erstes Lager mit <strong>Lager erstellen</strong>.
  </div>
  <div v-else class="camp-list">
    <router-link v-for="c in camps" :key="c.id" :to="`/camp/${c.id}`" class="camp-card">
      <div class="camp-card-icon"><Tent :size="22" aria-hidden="true" /></div>
      <div class="camp-card-body">
        <div class="camp-card-title">{{ c.title }}</div>
        <div v-if="c.motto" class="camp-card-motto">{{ c.motto }}</div>
        <div class="camp-card-meta">
          <span v-if="c.start_date">{{ formatDateRange(c.start_date, c.end_date) }}</span>
          <DepartmentBadge v-if="c.department" :department="c.department" />
          <span class="camp-role">{{ roleLabel(c.my_role) }}</span>
        </div>
      </div>
      <ChevronRight :size="18" aria-hidden="true" class="camp-card-chevron" />
    </router-link>
  </div>

  <div v-if="showCreate" class="modal-backdrop" @click.self="showCreate = false">
    <form class="modal modal--wide" role="dialog" aria-modal="true" aria-labelledby="camp-create-title" @submit.prevent="create">
      <h2 id="camp-create-title" class="modal-title">Lager erstellen</h2>
      <p class="modal-desc">Du wirst Lagerleitung. Blockarten, Status und Materiallisten werden mit Vorschlägen angelegt.</p>
      <div class="form-group">
        <label for="camp-title">Titel <span class="required">*</span></label>
        <input id="camp-title" v-model="form.title" required maxlength="120" placeholder="Sola 2027" />
      </div>
      <div class="form-row">
        <div class="form-group">
          <label for="camp-short">Kurztitel</label>
          <input id="camp-short" v-model="form.short_title" maxlength="32" placeholder="Sola" />
        </div>
        <div class="form-group">
          <label for="camp-dept">Stufe</label>
          <select id="camp-dept" v-model="form.department">
            <option value="">Keine</option>
            <option v-for="d in departments" :key="d.name" :value="d.name">{{ d.name }}</option>
          </select>
        </div>
      </div>
      <div class="form-group">
        <label for="camp-motto">Motto</label>
        <input id="camp-motto" v-model="form.motto" maxlength="200" placeholder="Harry Potter" />
      </div>
      <div class="form-section-title">Erster Lagerabschnitt</div>
      <div class="form-row form-row--3">
        <div class="form-group">
          <label for="camp-period">Name</label>
          <input id="camp-period" v-model="form.period_description" maxlength="120" placeholder="Hauptlager" />
        </div>
        <div class="form-group">
          <label for="camp-start">Von <span class="required">*</span></label>
          <input id="camp-start" v-model="form.start_date" type="date" required />
        </div>
        <div class="form-group">
          <label for="camp-end">Bis <span class="required">*</span></label>
          <input id="camp-end" v-model="form.end_date" type="date" required :min="form.start_date" />
        </div>
      </div>
      <ErrorAlert :error="createError" />
      <div class="modal-actions">
        <button type="button" class="btn-cancel" @click="showCreate = false">Abbrechen</button>
        <button type="submit" class="btn-primary" :disabled="creating">{{ creating ? 'Erstellen…' : 'Erstellen' }}</button>
      </div>
    </form>
  </div>
</template>

<script setup lang="ts">
import { onMounted, onUnmounted, reactive, ref } from 'vue'
import { useRouter } from 'vue-router'
import { ChevronRight, Plus, Tent } from 'lucide-vue-next'
import ErrorAlert from '../../components/ErrorAlert.vue'
import DepartmentBadge from '../../components/DepartmentBadge.vue'
import { useCamps } from '../../composables/useCamps'
import { usePermissions } from '../../composables/usePermissions'
import { formatApiError } from '../../composables/useApi'
import { user } from '../../composables/useAuth'
import { formatDateRange } from '../../utils/campProgram'
import { campRoleLabel as roleLabel } from '../../utils/campLabels'

const router = useRouter()
const { camps, campsLoading, fetchCamps, createCamp } = useCamps()
const { departments, fetchDepartments } = usePermissions()

const error = ref<string | null>(null)
const showCreate = ref(false)
const creating = ref(false)
const createError = ref<string | null>(null)
const form = reactive({ title: '', short_title: '', motto: '', department: '', period_description: 'Hauptlager', start_date: '', end_date: '' })

function openCreate() {
  Object.assign(form, { title: '', short_title: '', motto: '', department: user.value?.department ?? '', period_description: 'Hauptlager', start_date: '', end_date: '' })
  createError.value = null
  showCreate.value = true
}

async function create() {
  creating.value = true
  createError.value = null
  try {
    const full = await createCamp({
      title: form.title,
      short_title: form.short_title,
      motto: form.motto,
      department: form.department || null,
      period: { description: form.period_description, start_date: form.start_date, end_date: form.end_date },
    })
    showCreate.value = false
    void router.push(`/camp/${full.camp.id}`)
  } catch (e) {
    createError.value = formatApiError(e)
  } finally {
    creating.value = false
  }
}

function onKey(e: KeyboardEvent) {
  if (e.key === 'Escape') showCreate.value = false
}

onMounted(async () => {
  document.addEventListener('keydown', onKey)
  void fetchDepartments().catch(() => undefined)
  try {
    await fetchCamps()
  } catch (e) {
    error.value = formatApiError(e)
  }
})
onUnmounted(() => document.removeEventListener('keydown', onKey))
</script>

<style scoped>
.camp-intro {
  margin: -16px 0 24px;
  color: var(--text-muted);
  font-size: 0.92rem;
}
.camp-list {
  display: flex;
  flex-direction: column;
  gap: 12px;
}
.camp-card {
  display: flex;
  align-items: center;
  gap: 14px;
  padding: 16px 18px;
  background: var(--card-bg);
  border: 1px solid var(--card-border);
  border-radius: 10px;
  box-shadow: var(--card-shadow);
  color: inherit;
  text-decoration: none;
  transition: border-color 0.15s;
}
.camp-card:hover {
  border-color: var(--accent);
}
.camp-card-icon {
  display: grid;
  place-items: center;
  width: 42px;
  height: 42px;
  border-radius: 10px;
  background: var(--accent-bg);
  color: var(--accent);
  flex-shrink: 0;
}
.camp-card-body {
  flex: 1;
  min-width: 0;
}
.camp-card-title {
  font-weight: 700;
  font-size: 1.05rem;
}
.camp-card-motto {
  color: var(--text-muted);
  font-size: 0.9rem;
}
.camp-card-meta {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 8px;
  margin-top: 6px;
  font-size: 0.82rem;
  color: var(--text-secondary);
}
.camp-role {
  color: var(--text-muted);
}
.camp-card-chevron {
  color: var(--text-subtle);
}
</style>
