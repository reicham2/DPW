<template>
  <div v-if="camp" class="admin-wrap">
    <p v-if="!canManage" class="admin-note">Nur die Lagerleitung kann diese Einstellungen ändern.</p>
    <ErrorAlert :error="error" />

    <section class="admin-card">
      <h2>Lagerinfos</h2>
      <div class="form-row">
        <div class="form-group">
          <label for="ca-title">Titel <span v-if="savedFields['title']" :key="savedFields['title']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></label>
          <input id="ca-title" v-model="info.title" maxlength="120" :disabled="!canManage" @input="touchInfo('title')" />
        </div>
        <div class="form-group">
          <label for="ca-short">Kurztitel <span v-if="savedFields['short_title']" :key="savedFields['short_title']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></label>
          <input id="ca-short" v-model="info.short_title" maxlength="32" :disabled="!canManage" @input="touchInfo('short_title')" />
        </div>
      </div>
      <div class="form-row">
        <div class="form-group">
          <label for="ca-motto">Motto <span v-if="savedFields['motto']" :key="savedFields['motto']" class="field-saved-icon field-saved-icon--inline"><Save :size="12" aria-hidden="true" /></span></label>
          <input id="ca-motto" v-model="info.motto" maxlength="200" :disabled="!canManage" @input="touchInfo('motto')" />
        </div>
        <div class="form-group">
          <label for="ca-dept">Stufe</label>
          <select id="ca-dept" :value="camp.camp.department ?? ''" :disabled="!canManage" @change="saveCamp({ department: ($event.target as HTMLSelectElement).value || null })">
            <option value="">Keine</option>
            <option v-for="d in departments" :key="d.name" :value="d.name">{{ d.name }}</option>
          </select>
          <small class="admin-hint">Mitglieder dieser Stufe sehen das Lager als Gast.</small>
        </div>
      </div>
      <div class="form-section-title">Lagerplatz</div>
      <div class="form-row">
        <div class="form-group">
          <label for="ca-aname">Name</label>
          <input id="ca-aname" v-model="info.address_name" maxlength="200" :disabled="!canManage" @input="touchInfo('address_name')" />
        </div>
        <div class="form-group">
          <label for="ca-street">Strasse</label>
          <input id="ca-street" v-model="info.address_street" maxlength="200" :disabled="!canManage" @input="touchInfo('address_street')" />
        </div>
      </div>
      <div class="form-row">
        <div class="form-group">
          <label for="ca-zip">PLZ</label>
          <input id="ca-zip" v-model="info.address_zipcode" maxlength="20" :disabled="!canManage" @input="touchInfo('address_zipcode')" />
        </div>
        <div class="form-group">
          <label for="ca-city">Ort</label>
          <input id="ca-city" v-model="info.address_city" maxlength="100" :disabled="!canManage" @input="touchInfo('address_city')" />
        </div>
      </div>
    </section>

    <section class="admin-card">
      <h2>Lagerabschnitte</h2>
      <p class="admin-desc">Zum Beispiel Vorweekend und Hauptlager. Blöcke wandern mit, wenn du die Daten verschiebst.</p>
      <div v-for="p in periods" :key="p.id" class="admin-row admin-row--period">
        <input :value="p.description" maxlength="120" aria-label="Name des Abschnitts" placeholder="Name" :disabled="!canManage" @change="saveRes('periods', p.id, { description: val($event) })" />
        <input type="date" :value="p.start_date" aria-label="Von" :disabled="!canManage" @change="shiftPeriod(p.id, val($event), p.start_date, p.end_date)" />
        <input type="date" :value="p.end_date" aria-label="Bis" :min="p.start_date" :disabled="!canManage" @change="saveRes('periods', p.id, { end_date: val($event) })" />
        <button v-if="canManage && periods.length > 1" type="button" class="btn-remove-sm" aria-label="Abschnitt löschen" title="Abschnitt löschen" @click="removeRes('periods', p.id, `Abschnitt «${p.description}» mit allen Programmpunkten darin löschen?`)"><X :size="14" aria-hidden="true" /></button>
      </div>
      <button v-if="canManage" type="button" class="btn-add" @click="addPeriod">+ Lagerabschnitt</button>
    </section>

    <section class="admin-card">
      <h2>Blockarten</h2>
      <p class="admin-desc">Kürzel, Farbe im Programm und Nummerierung (z. B. LS 1, 2, 3 · LA A, B, C).</p>
      <div v-for="c in camp.categories" :key="c.id" class="admin-row admin-row--cat">
        <input type="color" :value="c.color" aria-label="Farbe" :disabled="!canManage" @change="saveRes('categories', c.id, { color: val($event) })" />
        <input :value="c.short" maxlength="8" aria-label="Kürzel" :disabled="!canManage" @change="saveRes('categories', c.id, { short: val($event) })" />
        <input :value="c.name" maxlength="80" aria-label="Name" :disabled="!canManage" @change="saveRes('categories', c.id, { name: val($event) })" />
        <select :value="c.numbering_style" aria-label="Nummerierung" :disabled="!canManage" @change="saveRes('categories', c.id, { numbering_style: val($event) })">
          <option v-for="(label, key) in NUMBERING_STYLE_LABELS" :key="key" :value="key">{{ label }}</option>
        </select>
        <button v-if="canManage" type="button" class="btn-remove-sm" aria-label="Blockart löschen" title="Blockart löschen" @click="removeRes('categories', c.id, `Blockart «${c.short}» löschen?`)"><X :size="14" aria-hidden="true" /></button>
      </div>
      <button v-if="canManage" type="button" class="btn-add" @click="addCategory">+ Blockart</button>
    </section>

    <section class="admin-card">
      <h2>Status</h2>
      <p class="admin-desc">Planungsstand eines Blocks, z. B. «In Planung» oder «Coach OK».</p>
      <div v-for="(l, i) in camp.progress_labels" :key="l.id" class="admin-row admin-row--label">
        <input :value="l.title" maxlength="60" aria-label="Status" :disabled="!canManage" @change="saveRes('progress-labels', l.id, { title: val($event), position: i })" />
        <button v-if="canManage" type="button" class="btn-remove-sm" aria-label="Status löschen" title="Status löschen" @click="removeRes('progress-labels', l.id, `Status «${l.title}» löschen?`)"><X :size="14" aria-hidden="true" /></button>
      </div>
      <button v-if="canManage" type="button" class="btn-add" @click="createRes('progress-labels', { title: 'Neuer Status', position: camp.progress_labels.length })">+ Status</button>
    </section>

    <section class="admin-card">
      <h2>Team</h2>
      <p class="admin-desc">Personen aus DPWeb. Lagerleitung verwaltet das Lager, Leiter*innen planen Programm und Material, Gäste lesen nur.</p>
      <div v-for="m in camp.members" :key="m.user_id" class="admin-row admin-row--member">
        <span class="admin-member"><span class="admin-dot" :style="{ background: m.avatar_color }" />{{ m.display_name }} <small>{{ m.department ?? '' }}</small></span>
        <select :value="m.role" aria-label="Rolle" :disabled="!canManage" @change="changeRole(m.user_id, val($event))">
          <option v-for="(label, key) in CAMP_ROLE_LABELS" :key="key" :value="key">{{ label }}</option>
        </select>
        <button v-if="canManage || m.user_id === user?.id" type="button" class="btn-remove-sm" :aria-label="m.user_id === user?.id ? 'Lager verlassen' : 'Aus dem Team entfernen'" :title="m.user_id === user?.id ? 'Lager verlassen' : 'Aus dem Team entfernen'" @click="removeMemberConfirm(m.user_id, m.display_name)"><X :size="14" aria-hidden="true" /></button>
      </div>
      <div v-if="canManage" class="admin-row admin-row--add">
        <select v-model="newMember" aria-label="Person hinzufügen">
          <option value="">Person wählen…</option>
          <option v-for="u in candidates" :key="u.id" :value="u.id">{{ u.display_name }}{{ u.department ? ` (${u.department})` : '' }}</option>
        </select>
        <select v-model="newRole" aria-label="Rolle der neuen Person">
          <option v-for="(label, key) in CAMP_ROLE_LABELS" :key="key" :value="key">{{ label }}</option>
        </select>
        <button type="button" class="btn-secondary" :disabled="!newMember" @click="addMemberNow">Hinzufügen</button>
      </div>
      <div v-if="canManage && departmentOptions.length" class="admin-row admin-row--add">
        <select v-model="newDepartment" aria-label="Ganze Stufe hinzufügen">
          <option value="">Ganze Stufe wählen…</option>
          <option v-for="d in departmentOptions" :key="d.name" :value="d.name">{{ d.name }} ({{ d.count }} {{ d.count === 1 ? 'Person' : 'Personen' }})</option>
        </select>
        <select v-model="newDepartmentRole" aria-label="Rolle für die Stufe">
          <option v-for="(label, key) in CAMP_ROLE_LABELS" :key="key" :value="key">{{ label }}</option>
        </select>
        <button type="button" class="btn-secondary" :disabled="!newDepartment" @click="addDepartmentNow">Stufe hinzufügen</button>
      </div>
      <p v-if="departmentNotice" class="admin-desc">{{ departmentNotice }}</p>
    </section>

    <section class="admin-card">
      <h2>Materiallisten</h2>
      <div v-for="l in camp.material_lists" :key="l.id" class="admin-row admin-row--label">
        <input :value="l.name" maxlength="80" aria-label="Name der Liste" :disabled="!canEdit" @change="saveRes('material-lists', l.id, { name: val($event) })" />
        <button v-if="canEdit" type="button" class="btn-remove-sm" aria-label="Liste löschen" title="Liste löschen" @click="removeRes('material-lists', l.id, `Liste «${l.name}» mit allem Material darauf löschen?`)"><X :size="14" aria-hidden="true" /></button>
      </div>
      <button v-if="canEdit" type="button" class="btn-add" @click="createRes('material-lists', { name: 'Neue Liste' })">+ Materialliste</button>
    </section>

    <section v-if="canManage" class="admin-card admin-card--danger">
      <h2>Lager löschen</h2>
      <p class="admin-desc">Löscht das Lager mit Programm, Team und Material endgültig.</p>
      <button type="button" class="btn-danger" :disabled="deleting" @click="removeCamp">{{ deleting ? 'Wird gelöscht…' : 'Lager endgültig löschen' }}</button>
    </section>
  </div>
</template>

<script setup lang="ts">
import { computed, onMounted, reactive, ref, watch } from 'vue'
import { useRouter } from 'vue-router'
import { Save, X } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import type { CampRole } from '../../types'
import { type CampResourceKind, useCamps, useCampLookups } from '../../composables/useCamps'
import { usePermissions } from '../../composables/usePermissions'
import { useUsers } from '../../composables/useUsers'
import { user } from '../../composables/useAuth'
import { useAutosave } from '../../composables/useAutosave'
import { useSavedIndicator } from '../../composables/useSavedIndicator'
import { formatApiError } from '../../composables/useApi'
import { CAMP_ROLE_LABELS, NUMBERING_STYLE_LABELS } from '../../utils/campLabels'
import { periodDayCount } from '../../utils/campProgram'

type InfoField = 'title' | 'short_title' | 'motto' | 'address_name' | 'address_street' | 'address_zipcode' | 'address_city'

const router = useRouter()
const { current: camp, updateCamp, deleteCamp, createResource, updateResource, deleteResource, addMember, addDepartmentMembers, updateMember, removeMember } = useCamps()
const { canEdit, canManage, periods } = useCampLookups()
const { departments, fetchDepartments } = usePermissions()
const { users, fetchUsers } = useUsers()

const error = ref<string | null>(null)
const deleting = ref(false)
const newMember = ref('')
const newRole = ref<CampRole>('member')

const info = reactive<Record<InfoField, string>>({ title: '', short_title: '', motto: '', address_name: '', address_street: '', address_zipcode: '', address_city: '' })
const pending = new Set<InfoField>()
const { savedFields, markFieldDirty, showSavedIndicator } = useSavedIndicator()
const { scheduleAutoSave } = useAutosave(async () => {
  if (!pending.size) return
  const fields = [...pending]
  pending.clear()
  const patch: Record<string, string> = {}
  for (const f of fields) patch[f] = info[f]
  try {
    await updateCamp(patch)
    error.value = null
    showSavedIndicator()
  } catch (e) {
    error.value = formatApiError(e)
  }
})
watch(() => camp.value?.camp, (c) => {
  if (!c) return
  for (const f of Object.keys(info) as InfoField[]) if (!pending.has(f)) info[f] = c[f] ?? ''
}, { immediate: true })
function touchInfo(f: InfoField) {
  pending.add(f)
  markFieldDirty(f)
  scheduleAutoSave()
}

const candidates = computed(() => {
  const inTeam = new Set(camp.value?.members.map((m) => m.user_id))
  return [...users.value].filter((u) => !inTeam.has(u.id)).sort((a, b) => a.display_name.localeCompare(b.display_name))
})

function val(e: Event): string {
  return (e.target as HTMLInputElement).value
}

async function run(fn: () => Promise<unknown>) {
  try {
    await fn()
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  }
}

const saveCamp = (patch: Record<string, unknown>) => run(() => updateCamp(patch))
const saveRes = (kind: CampResourceKind, id: string, patch: Record<string, unknown>) => run(() => updateResource(kind, id, patch))
const createRes = (kind: CampResourceKind, body: Record<string, unknown>) => run(() => createResource(kind, body))
function removeRes(kind: CampResourceKind, id: string, question: string) {
  if (window.confirm(question)) void run(() => deleteResource(kind, id))
}

/** Moving the start keeps the period's length. */
function shiftPeriod(id: string, start: string, oldStart: string, oldEnd: string) {
  if (!start) return
  const days = periodDayCount({ start_date: oldStart, end_date: oldEnd })
  const d = new Date(`${start}T12:00:00Z`)
  d.setUTCDate(d.getUTCDate() + days - 1)
  void saveRes('periods', id, { start_date: start, end_date: d.toISOString().slice(0, 10) })
}

function addPeriod() {
  const last = periods.value[periods.value.length - 1]
  const base = last ? new Date(`${last.end_date}T12:00:00Z`) : new Date()
  base.setUTCDate(base.getUTCDate() + 1)
  const start = base.toISOString().slice(0, 10)
  base.setUTCDate(base.getUTCDate() + 1)
  void createRes('periods', { description: 'Neuer Abschnitt', start_date: start, end_date: base.toISOString().slice(0, 10) })
}

function addCategory() {
  void createRes('categories', { short: 'NEU', name: 'Neue Blockart', color: '#9c27b0', numbering_style: '1', position: camp.value?.categories.length ?? 0 })
}

function changeRole(userId: string, role: string) {
  void run(() => updateMember(userId, role as CampRole))
}

// Whole departments: every user of the Stufe who is not in the team yet.
const newDepartment = ref('')
const newDepartmentRole = ref<CampRole>('member')
const departmentNotice = ref('')
const departmentOptions = computed(() => {
  const inTeam = new Set(camp.value?.members.map((m) => m.user_id))
  const counts = new Map<string, number>()
  for (const u of users.value) {
    if (!u.department || inTeam.has(u.id)) continue
    counts.set(u.department, (counts.get(u.department) ?? 0) + 1)
  }
  return [...counts].map(([name, count]) => ({ name, count })).sort((a, b) => a.name.localeCompare(b.name))
})
function addDepartmentNow() {
  const department = newDepartment.value
  void run(async () => {
    const result = await addDepartmentMembers(department, newDepartmentRole.value)
    const n = result?.added ?? 0
    departmentNotice.value = n === 1 ? `1 Person aus ${department} hinzugefügt.` : `${n} Personen aus ${department} hinzugefügt.`
    newDepartment.value = ''
  })
}

function addMemberNow() {
  const id = newMember.value
  void run(async () => {
    await addMember(id, newRole.value)
    newMember.value = ''
  })
}

function removeMemberConfirm(userId: string, name: string) {
  const self = userId === user.value?.id
  if (!window.confirm(self ? 'Lager verlassen?' : `${name} aus dem Team entfernen?`)) return
  void run(async () => {
    await removeMember(userId)
    if (self && !canEdit.value) void router.push('/camp')
  })
}

async function removeCamp() {
  if (!window.confirm(`Lager «${camp.value?.camp.title}» endgültig löschen?`)) return
  deleting.value = true
  try {
    await deleteCamp()
    void router.push('/camp')
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    deleting.value = false
  }
}

onMounted(() => {
  void fetchDepartments().catch(() => undefined)
  void fetchUsers()
})
</script>

<style scoped>
.admin-wrap {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(420px, 1fr));
  gap: 16px;
  max-width: 1200px;
  margin: 0 auto;
}
.admin-note {
  grid-column: 1 / -1;
  color: var(--text-muted);
}
.admin-card {
  background: var(--card-bg);
  border: 1px solid var(--card-border);
  border-radius: 10px;
  box-shadow: var(--card-shadow);
  padding: 16px 20px 20px;
}
.admin-card h2 {
  font-size: 1.05rem;
  font-weight: 700;
  margin-bottom: 8px;
}
.admin-card--danger h2 {
  color: var(--error-color);
}
.admin-desc,
.admin-hint {
  color: var(--text-muted);
  font-size: 0.85rem;
  margin-bottom: 10px;
  display: block;
}
.admin-row {
  display: grid;
  gap: 6px;
  align-items: center;
  margin-bottom: 6px;
}
.admin-row input:not([type='color']),
.admin-row select {
  width: 100%;
  padding: 6px 8px;
  border: 1px solid var(--input-border);
  border-radius: 7px;
  background: var(--input-bg);
  color: var(--input-color);
  font: inherit;
  font-size: 0.88rem;
}
.admin-row input[type='color'] {
  width: 36px;
  height: 32px;
  border: 1px solid var(--input-border);
  border-radius: 7px;
  padding: 2px;
  background: var(--input-bg);
}
.admin-row--period { grid-template-columns: 1fr 140px 140px 28px; }
.admin-row--cat { grid-template-columns: 36px 70px 1fr 130px 28px; }
.admin-row--label { grid-template-columns: 1fr 28px; }
.admin-row--member { grid-template-columns: 1fr 170px 28px; }
.admin-row--add { grid-template-columns: 1fr 170px auto; margin-top: 10px; }
.admin-member {
  display: flex;
  align-items: center;
  gap: 8px;
  font-weight: 600;
  font-size: 0.9rem;
}
.admin-member small {
  color: var(--text-muted);
  font-weight: 400;
}
.admin-dot {
  width: 10px;
  height: 10px;
  border-radius: 50%;
}
@media (max-width: 640px) {
  .admin-wrap {
    grid-template-columns: 1fr;
  }
  .admin-row--period { grid-template-columns: 1fr 1fr 28px; }
  .admin-row--period input:first-child { grid-column: 1 / -1; }
  .admin-row--cat { grid-template-columns: 36px 60px 1fr 28px; }
  .admin-row--cat select { grid-column: 2 / 4; }
  .admin-row--member, .admin-row--add { grid-template-columns: 1fr 1fr 28px; }
}
</style>
