<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref } from 'vue'
import { ArrowDown, ArrowUp, ChevronDown, ChevronRight, FileSpreadsheet, Globe, History, RefreshCw, Settings, Undo2 } from 'lucide-vue-next'
import ErrorAlert from './ErrorAlert.vue'
import DepartmentBadge from './DepartmentBadge.vue'
import { usePermissions } from '../composables/usePermissions'
import { useActivityImport, type ActivityImportBatch, type ActivityImportResult } from '../composables/useActivityImport'
import {
  ImportFileError,
  MAX_IMPORT_FILE_BYTES,
  applyDuplicateFlags,
  buildImportPlan,
  formatImportDate,
  parseDateList,
  planCandidates,
  readFirstWorksheet,
  selectedItems,
  type ActivityImportConfig,
  type DateList,
  type ImportType,
  type ImportPlan,
  type PlannedDepartment,
  type PlannedRow,
  type WorkbookSheet,
} from '../utils/activityImport'

const { departments: departmentRecords, fetchDepartments } = usePermissions()
const api = useActivityImport()

const section = ref<'import' | 'history' | 'settings'>('import')
const config = ref<ActivityImportConfig | null>(null)
const loading = ref(true)
const loadError = ref<string | null>(null)

const departmentNames = computed(() => departmentRecords.value.map(d => d.name))
const wpConfigured = ref(false)
const templateDepartments = ref<string[]>([])

onMounted(async () => {
  try {
    const [loaded] = await Promise.all([api.fetchConfig(), fetchDepartments(), loadBatches()])
    wpConfigured.value = loaded.wp_configured === true
    templateDepartments.value = loaded.default_event_template_departments ?? []
    config.value = { legend: loaded.legend, types: loaded.types, departments: loaded.departments }
  } catch (e) {
    loadError.value = e instanceof Error ? e.message : String(e)
  } finally {
    loading.value = false
  }
})

function errorText(e: unknown): string {
  return e instanceof Error ? e.message : String(e)
}

function formatTimestamp(iso: string | null): string {
  if (!iso) return '—'
  return new Date(iso).toLocaleString('de-CH', { dateStyle: 'medium', timeStyle: 'short' })
}

// ── Import ──────────────────────────────────────────────────────────────────

const fileInput = ref<HTMLInputElement | null>(null)
const fileName = ref('')
const sheet = ref<WorkbookSheet | null>(null)
const dateList = ref<DateList | null>(null)
const yearForTextDates = ref<number | null>(null)
const plan = ref<ImportPlan | null>(null)
const busy = ref(false)
const importError = ref<string | null>(null)
const importResult = ref<ActivityImportResult | null>(null)
const showSkipped = ref(false)
const publishEvents = ref(false)

const planDepartments = computed(() => {
  const mapped = config.value?.departments.filter(m => m.codes.length > 0).map(m => m.department) ?? []
  return departmentNames.value.filter(name => mapped.includes(name))
})

const selected = computed(() => (plan.value ? selectedItems(plan.value) : []))
const totals = computed(() => {
  const out: Record<string, number> = {}
  for (const item of selected.value) out[item.department] = (out[item.department] ?? 0) + 1
  return out
})
const duplicateCount = computed(() =>
  plan.value?.rows.reduce((n, row) => n + row.departments.filter(d => d.duplicate).length, 0) ?? 0)
const rowsWithoutDepartment = computed(() => plan.value?.rows.filter(row => !row.departments.some(d => d.matched)).length ?? 0)
const departmentsWithoutEventTemplate = computed(() =>
  Object.keys(totals.value).filter(department => !templateDepartments.value.includes(department)))
const unknownCodes = computed(() => {
  const codes = new Set<string>()
  for (const row of plan.value?.rows ?? []) for (const code of row.unknownCodes) codes.add(code)
  return [...codes]
})

function resetImport() {
  fileName.value = ''
  sheet.value = null
  dateList.value = null
  plan.value = null
  importError.value = null
  showSkipped.value = false
  if (fileInput.value) fileInput.value.value = ''
}

async function onFileSelected(event: Event) {
  const file = (event.target as HTMLInputElement).files?.[0]
  importResult.value = null
  importError.value = null
  plan.value = null
  if (!file) return
  if (file.size > MAX_IMPORT_FILE_BYTES) {
    importError.value = 'Die Datei ist grösser als 10 MB.'
    return
  }
  busy.value = true
  try {
    fileName.value = file.name
    sheet.value = readFirstWorksheet(new Uint8Array(await file.arrayBuffer()))
    const detected = parseDateList(sheet.value)
    yearForTextDates.value = detected.year ?? new Date().getFullYear() + 1
    await rebuildPlan()
  } catch (e) {
    sheet.value = null
    importError.value = e instanceof ImportFileError ? e.message : `Die Datei konnte nicht gelesen werden: ${errorText(e)}`
  } finally {
    busy.value = false
  }
}

async function rebuildPlan() {
  if (!sheet.value || !config.value) return
  dateList.value = parseDateList(sheet.value, yearForTextDates.value)
  const next = buildImportPlan(dateList.value, config.value, departmentNames.value)
  const candidates = planCandidates(next)
  if (candidates.length > 0) applyDuplicateFlags(next, await api.checkDuplicates(candidates))
  plan.value = next
}

async function onYearChanged() {
  busy.value = true
  importError.value = null
  try {
    await rebuildPlan()
  } catch (e) {
    importError.value = errorText(e)
  } finally {
    busy.value = false
  }
}

function cellFor(row: PlannedRow, department: string): PlannedDepartment | undefined {
  return row.departments.find(d => d.department === department)
}

async function runImport() {
  if (!plan.value || selected.value.length === 0) return
  busy.value = true
  importError.value = null
  try {
    importResult.value = await api.importActivities(fileName.value, selected.value, publishEvents.value && wpConfigured.value)
    resetImport()
    if (importResult.value.publish_events) pollFor(15_000)
    await loadBatches()
  } catch (e) {
    importError.value = errorText(e)
  } finally {
    busy.value = false
  }
}

// ── History & undo ──────────────────────────────────────────────────────────

const batches = ref<ActivityImportBatch[]>([])
const undoDays = ref(14)
const historyError = ref<string | null>(null)
const undoTarget = ref<ActivityImportBatch | null>(null)
const undoing = ref(false)
const undoMessage = ref<string | null>(null)

async function loadBatches() {
  historyError.value = null
  try {
    const result = await api.fetchBatches()
    batches.value = result.batches
    undoDays.value = result.undo_days
  } catch (e) {
    historyError.value = errorText(e)
  }
  schedulePoll()
}

// Website events are published and removed in the background; refresh while that runs.
const POLL_INTERVAL_MS = 2000
let pollTimer: ReturnType<typeof setTimeout> | null = null
let pollUntil = 0
let unmounted = false

function pollFor(ms: number) {
  pollUntil = Math.max(pollUntil, Date.now() + ms)
  schedulePoll()
}

function schedulePoll() {
  if (unmounted || pollTimer) return
  const running = batches.value.some(b => b.website_sync_running)
  if (!running && Date.now() >= pollUntil) return
  pollTimer = setTimeout(() => {
    pollTimer = null
    void loadBatches()
  }, POLL_INTERVAL_MS)
}

onUnmounted(() => {
  unmounted = true
  if (pollTimer) clearTimeout(pollTimer)
})

function websiteRetryable(batch: ActivityImportBatch): boolean {
  if (!wpConfigured.value || batch.website_sync_running) return false
  if (batch.undone_at) return batch.pending_website_deletions > 0
  return batch.publish_events && batch.published_count < batch.publication_count
}

async function retryWebsite(batch: ActivityImportBatch) {
  historyError.value = null
  try {
    await api.retryWebsiteSync(batch.id)
    pollFor(10_000)
    await loadBatches()
  } catch (e) {
    historyError.value = errorText(e)
  }
}

async function confirmUndo() {
  if (!undoTarget.value) return
  undoing.value = true
  historyError.value = null
  try {
    const result = await api.undoBatch(undoTarget.value.id)
    undoMessage.value = `${result.deleted_count} importierte Aktivitäten wurden gelöscht.`
    if (result.website_events_to_remove > 0) {
      undoMessage.value += ` ${result.website_events_to_remove} Events werden im Hintergrund von der Website entfernt.`
      pollFor(15_000)
    }
    undoTarget.value = null
    await loadBatches()
  } catch (e) {
    historyError.value = errorText(e)
    undoTarget.value = null
  } finally {
    undoing.value = false
  }
}

function openHistory() {
  section.value = 'history'
  undoMessage.value = null
  void loadBatches()
}

// ── Settings ────────────────────────────────────────────────────────────────

const draft = ref<ActivityImportConfig | null>(null)
const settingsError = ref<string | null>(null)
const settingsSaved = ref(false)
const savingSettings = ref(false)

function openSettings() {
  section.value = 'settings'
  settingsError.value = null
  settingsSaved.value = false
  if (config.value) draft.value = JSON.parse(JSON.stringify(config.value)) as ActivityImportConfig
}

function departmentCodes(department: string): string[] {
  return draft.value?.departments.find(m => m.department === department)?.codes ?? []
}

function toggleDepartmentCode(department: string, code: string) {
  if (!draft.value) return
  let mapping = draft.value.departments.find(m => m.department === department)
  if (!mapping) {
    mapping = { department, codes: [] }
    draft.value.departments.push(mapping)
  }
  mapping.codes = mapping.codes.includes(code) ? mapping.codes.filter(c => c !== code) : [...mapping.codes, code]
}

function renameLegendCode(index: number, value: string) {
  if (!draft.value) return
  const previous = draft.value.legend[index].code
  draft.value.legend[index].code = value
  for (const mapping of draft.value.departments)
    mapping.codes = mapping.codes.map(code => (code === previous ? value : code))
}

function removeLegendEntry(index: number) {
  if (!draft.value) return
  const [removed] = draft.value.legend.splice(index, 1)
  for (const mapping of draft.value.departments) mapping.codes = mapping.codes.filter(code => code !== removed.code)
}

function addLegendEntry() {
  draft.value?.legend.push({ code: '', label: '' })
}

// Activity types: the default list ('') and one collapsible entry per Stufe.
const openTypeLists = ref(new Set<string>())
const typeListKeys = computed(() => ['', ...departmentNames.value])

function toggleTypeList(key: string) {
  const open = new Set(openTypeLists.value)
  if (open.has(key)) open.delete(key)
  else open.add(key)
  openTypeLists.value = open
}

function ownTypes(department: string): ImportType[] | null {
  return draft.value?.departments.find(m => m.department === department)?.types ?? null
}

/** The list edited under `key`: the defaults for '', else the Stufe's own types (null = uses defaults). */
function typeListFor(key: string): ImportType[] | null {
  return key ? ownTypes(key) : draft.value?.types ?? null
}

function typeSummary(key: string): string {
  const list = typeListFor(key)
  if (!list) return 'Standardtypen'
  if (!key) return `${list.length} ${list.length === 1 ? 'Typ' : 'Typen'}`
  return list.length === 1 ? '1 eigener Typ' : `${list.length} eigene Typen`
}

function setOwnTypes(department: string, own: boolean) {
  if (!draft.value) return
  let mapping = draft.value.departments.find(m => m.department === department)
  if (!mapping) {
    mapping = { department, codes: [] }
    draft.value.departments.push(mapping)
  }
  // A Stufe starts from a copy of the default types and can then be changed on its own.
  mapping.types = own ? (JSON.parse(JSON.stringify(draft.value.types)) as ImportType[]) : null
}

function addType(types: ImportType[]) {
  types.push({ name: '', pattern: '', start_time: '13:00', end_time: '16:00', enabled: true })
}

function moveType(types: ImportType[], index: number, delta: number) {
  const target = index + delta
  if (target < 0 || target >= types.length) return
  ;[types[index], types[target]] = [types[target], types[index]]
}

async function saveSettings() {
  if (!draft.value) return
  savingSettings.value = true
  settingsError.value = null
  settingsSaved.value = false
  try {
    const payload: ActivityImportConfig = {
      legend: draft.value.legend.map(l => ({ code: l.code.trim(), label: l.label.trim() })),
      types: draft.value.types,
      departments: draft.value.departments
        .filter(m => departmentNames.value.includes(m.department))
        .map(m => ({ department: m.department, codes: m.codes.filter(Boolean), types: m.types ?? null }))
        .filter(m => m.codes.length > 0 || m.types),
    }
    config.value = await api.saveConfig(payload)
    draft.value = JSON.parse(JSON.stringify(config.value)) as ActivityImportConfig
    settingsSaved.value = true
  } catch (e) {
    settingsError.value = errorText(e)
  } finally {
    savingSettings.value = false
  }
}
</script>

<template>
  <div class="import-manager">
    <div class="section-header">
      <h2>Aktivitäten aus der Datenliste importieren</h2>
      <p class="section-desc">
        Lade die Excel-Datenliste (.xlsx oder .xlsm) hoch. Vor dem Import zeigt eine Vorschau, welche Aktivitäten
        pro Stufe erstellt werden. Ein Import kann {{ undoDays }} Tage lang vollständig rückgängig gemacht werden.
      </p>
    </div>

    <nav class="import-subnav" aria-label="Import">
      <button type="button" class="subnav-btn" :class="{ 'subnav-btn--active': section === 'import' }" @click="section = 'import'">
        <FileSpreadsheet :size="15" aria-hidden="true" /> Datei importieren
      </button>
      <button type="button" class="subnav-btn" :class="{ 'subnav-btn--active': section === 'history' }" @click="openHistory">
        <History :size="15" aria-hidden="true" /> Verlauf &amp; Rückgängig
      </button>
      <button type="button" class="subnav-btn" :class="{ 'subnav-btn--active': section === 'settings' }" @click="openSettings">
        <Settings :size="15" aria-hidden="true" /> Einstellungen
      </button>
    </nav>

    <div v-if="loading" class="loading">Lade Importeinstellungen...</div>
    <ErrorAlert :error="loadError" />

    <!-- ── Datei importieren ─────────────────────────────────────────────── -->
    <section v-if="!loading && config && section === 'import'" class="import-section">
      <div v-if="importResult" class="notice notice--success" role="status">
        {{ importResult.created_count }} Aktivitäten wurden erstellt<template v-if="importResult.skipped_count">,
        {{ importResult.skipped_count }} bereits vorhandene übersprungen</template>.
        Unter <button type="button" class="link-btn" @click="openHistory">Verlauf &amp; Rückgängig</button>
        kann der Import {{ importResult.undo_days }} Tage lang vollständig gelöscht werden.
        <template v-if="importResult.publish_events">
          Die Events werden im Hintergrund auf der Website veröffentlicht; den Stand zeigt der Verlauf.
        </template>
      </div>

      <div class="upload-row">
        <label class="btn-primary upload-btn" :class="{ 'upload-btn--busy': busy }">
          <FileSpreadsheet :size="16" aria-hidden="true" />
          {{ fileName ? 'Andere Datei wählen' : 'Excel-Datei wählen' }}
          <input
            ref="fileInput"
            type="file"
            accept=".xlsx,.xlsm,application/vnd.openxmlformats-officedocument.spreadsheetml.sheet,application/vnd.ms-excel.sheet.macroEnabled.12"
            class="visually-hidden"
            :disabled="busy"
            data-testid="import-file"
            @change="onFileSelected"
          />
        </label>
        <span v-if="fileName" class="file-name">{{ fileName }}</span>
        <span v-if="busy" class="muted">Wird verarbeitet...</span>
      </div>

      <p v-if="planDepartments.length === 0" class="notice notice--warning">
        Noch keiner Stufe sind Codes zugeordnet. Lege unter
        <button type="button" class="link-btn" @click="openSettings">Einstellungen</button>
        fest, bei welchen Codes in «Wer?» eine Aktivität für eine Stufe erstellt wird.
      </p>

      <ErrorAlert :error="importError" />

      <template v-if="plan && dateList">
        <div class="plan-meta">
          <span><strong>{{ dateList.title || 'Datenliste' }}</strong> — {{ dateList.rows.length }} Termine gelesen</span>
          <label class="year-field">
            Jahr für Daten ohne Jahresangabe
            <input v-model.number="yearForTextDates" type="number" min="2000" max="2100" class="form-input year-input" @change="onYearChanged" />
          </label>
        </div>

        <div class="plan-summary" data-testid="import-summary">
          <strong>{{ selected.length }} Aktivitäten werden erstellt</strong>
          <span v-for="department in planDepartments" :key="department" class="summary-chip">
            <DepartmentBadge :department="department" /> {{ totals[department] ?? 0 }}
          </span>
        </div>
        <p v-if="duplicateCount" class="notice notice--info">
          {{ duplicateCount }} Aktivitäten existieren bereits (gleiche Stufe, gleiches Datum und gleicher Titel) und werden nicht erneut erstellt.
        </p>
        <p v-if="rowsWithoutDepartment" class="notice notice--info">
          {{ rowsWithoutDepartment }} passende Termine enthalten in «Wer?» keinen Code einer Stufe und sind deshalb nicht angewählt.
        </p>
        <p v-if="unknownCodes.length" class="notice notice--warning">
          Unbekannte Codes in «Wer?»: {{ unknownCodes.join(', ') }}. Sie fehlen in der Legende und lösen keine Aktivität aus.
        </p>

        <p v-if="plan.rows.length" class="muted">
          Angewählt sind die Stufen laut «Wer?». Weitere Stufen lassen sich per Klick ebenfalls importieren.
          «–» heisst: Kein Aktivitätstyp dieser Stufe passt zum Titel.
        </p>
        <div v-if="plan.rows.length" class="table-wrap">
          <table class="plan-table" data-testid="import-plan">
            <thead>
              <tr>
                <th>Datum</th>
                <th>Titel</th>
                <th>Typ / Zeit</th>
                <th>Wer?</th>
                <th v-for="department in planDepartments" :key="department" class="dept-col">
                  <DepartmentBadge :department="department" />
                </th>
              </tr>
            </thead>
            <tbody>
              <tr v-for="row in plan.rows" :key="row.rowNumber">
                <td class="nowrap">
                  {{ formatImportDate(row.date) }}
                  <span v-if="row.endDate" class="muted">bis {{ formatImportDate(row.endDate) }}</span>
                </td>
                <td>{{ row.title }}</td>
                <td v-if="row.mixedTypes" class="nowrap muted">je nach Stufe</td>
                <td v-else class="nowrap">{{ row.typeName }}<br /><span class="muted">{{ row.start_time }}–{{ row.end_time }}</span></td>
                <td class="muted">{{ row.wer || '—' }}</td>
                <td v-for="department in planDepartments" :key="department" class="dept-col">
                  <template v-if="cellFor(row, department)">
                    <span v-if="cellFor(row, department)!.duplicate" class="state state--exists">vorhanden</span>
                    <input
                      v-else
                      :checked="cellFor(row, department)!.selected"
                      type="checkbox"
                      :class="{ 'manual-pick': !cellFor(row, department)!.matched }"
                      :title="cellFor(row, department)!.matched ? 'Laut «Wer?» für diese Stufe' : 'Nicht in «Wer?» – anklicken, um trotzdem zu importieren'"
                      @change="cellFor(row, department)!.selected = ($event.target as HTMLInputElement).checked"
                      :aria-label="`${row.title} am ${formatImportDate(row.date)} für ${department} erstellen`"
                    />
                    <span v-if="row.mixedTypes" class="cell-time muted">
                      {{ cellFor(row, department)!.start_time }}–{{ cellFor(row, department)!.end_time }}
                    </span>
                  </template>
                  <span v-else class="state state--none" aria-label="nicht erstellt">–</span>
                </td>
              </tr>
            </tbody>
            <tfoot>
              <tr>
                <td colspan="4"><strong>Total</strong></td>
                <td v-for="department in planDepartments" :key="department" class="dept-col">
                  <strong>{{ totals[department] ?? 0 }}</strong>
                </td>
              </tr>
            </tfoot>
          </table>
        </div>
        <p v-else class="empty-hint">Kein Termin passt zu einem aktiven Aktivitätstyp.</p>

        <button type="button" class="link-btn skipped-toggle" @click="showSkipped = !showSkipped">
          {{ showSkipped ? 'Nicht importierte Termine ausblenden' : `Nicht importierte Termine anzeigen (${plan.skipped.length})` }}
        </button>
        <div v-if="showSkipped" class="table-wrap">
          <table class="plan-table plan-table--compact">
            <thead><tr><th>Zeile</th><th>Datum</th><th>Titel</th><th>Wer?</th></tr></thead>
            <tbody>
              <tr v-for="row in plan.skipped" :key="row.rowNumber">
                <td>{{ row.rowNumber }}</td>
                <td class="nowrap">{{ formatImportDate(row.date) }}</td>
                <td>{{ row.title }}</td>
                <td class="muted">{{ row.wer || '—' }}</td>
              </tr>
            </tbody>
          </table>
        </div>

        <div class="publish-option">
          <label class="publish-label" :class="{ 'publish-label--disabled': !wpConfigured }">
            <input v-model="publishEvents" type="checkbox" :disabled="!wpConfigured" data-testid="import-publish" />
            <Globe :size="16" aria-hidden="true" />
            Alle Aktivitäten zusätzlich als Event auf der Website veröffentlichen
          </label>
          <p v-if="!wpConfigured" class="muted">
            Nicht verfügbar: Die WordPress-Anbindung ist unter System &gt; Einstellungen nicht konfiguriert.
          </p>
          <p v-else class="muted">
            Titel und Inhalt kommen aus der Standard-Eventvorlage der jeweiligen Stufe, wie bei «Als Event veröffentlichen».
          </p>
          <p v-if="wpConfigured && publishEvents && departmentsWithoutEventTemplate.length" class="notice notice--warning">
            Ohne Standard-Eventvorlage: {{ departmentsWithoutEventTemplate.join(', ') }}. Diese Events erhalten den
            Aktivitätstitel und einen leeren Inhalt.
          </p>
        </div>

        <div class="import-actions">
          <button type="button" class="btn-primary" :disabled="busy || selected.length === 0" data-testid="import-confirm" @click="runImport">
            {{ selected.length }} Aktivitäten importieren{{ publishEvents && wpConfigured ? ' und veröffentlichen' : '' }}
          </button>
          <button type="button" class="btn-cancel" :disabled="busy" @click="resetImport">Abbrechen</button>
        </div>
      </template>
    </section>

    <!-- ── Verlauf & Rückgängig ──────────────────────────────────────────── -->
    <section v-if="!loading && section === 'history'" class="import-section">
      <div v-if="undoMessage" class="notice notice--success" role="status">{{ undoMessage }}</div>
      <ErrorAlert :error="historyError" />
      <div v-if="batches.length" class="table-wrap">
        <table class="plan-table">
          <thead>
            <tr><th>Importiert</th><th>Datei</th><th>Aktivitäten</th><th>Website</th><th>Status</th><th></th></tr>
          </thead>
          <tbody>
            <tr v-for="batch in batches" :key="batch.id">
              <td class="nowrap">{{ formatTimestamp(batch.created_at) }}<br /><span class="muted">{{ batch.created_by_name }}</span></td>
              <td>{{ batch.file_name || '—' }}</td>
              <td class="nowrap">
                {{ batch.activity_count }} erstellt
                <template v-if="!batch.undone_at">
                  <br /><span class="muted">{{ batch.remaining_count }} noch vorhanden<template v-if="batch.modified_count">, {{ batch.modified_count }} seither bearbeitet</template></span>
                </template>
              </td>
              <td data-testid="batch-website">
                <template v-if="batch.website_sync_running">
                  <span class="sync-running"><RefreshCw :size="13" aria-hidden="true" /> Wird abgeglichen…</span>
                  <br v-if="batch.publish_events && !batch.undone_at" />
                </template>
                <template v-if="batch.undone_at">
                  <template v-if="batch.pending_website_deletions">{{ batch.pending_website_deletions }} Website-Events noch nicht gelöscht</template>
                  <template v-else-if="batch.publish_events">Website-Events gelöscht</template>
                  <template v-else>—</template>
                </template>
                <template v-else-if="batch.publish_events">
                  {{ batch.published_count }} von {{ batch.publication_count }} Events veröffentlicht
                </template>
                <template v-else>—</template>
                <div v-if="websiteRetryable(batch)">
                  <button type="button" class="link-btn" @click="retryWebsite(batch)">Erneut versuchen</button>
                </div>
              </td>
              <td>
                <template v-if="batch.undone_at">
                  Rückgängig gemacht am {{ formatTimestamp(batch.undone_at) }}
                  <span class="muted">({{ batch.undone_count ?? 0 }} gelöscht, {{ batch.undone_by_name }})</span>
                </template>
                <template v-else-if="batch.can_undo">Rückgängig möglich bis {{ formatTimestamp(batch.undo_until) }}</template>
                <template v-else>Abgeschlossen (älter als {{ undoDays }} Tage)</template>
              </td>
              <td>
                <button
                  v-if="batch.can_undo"
                  type="button"
                  class="btn-danger btn-small"
                  :disabled="undoing"
                  @click="undoTarget = batch"
                >
                  <Undo2 :size="14" aria-hidden="true" /> Rückgängig
                </button>
              </td>
            </tr>
          </tbody>
        </table>
      </div>
      <p v-else-if="!historyError" class="empty-hint">Es wurden noch keine Aktivitäten importiert.</p>
    </section>

    <!-- ── Einstellungen ─────────────────────────────────────────────────── -->
    <section v-if="!loading && draft && section === 'settings'" class="import-section settings">
      <h3>Aktivitätstypen</h3>
      <p class="section-desc">
        Ein Termin wird importiert, wenn seine Spalte «Aktivität» den Suchbegriff enthält (Gross-/Kleinschreibung egal).
        Passen mehrere Typen, gilt der oberste. Der Titel ist der Text aus der Spalte «Aktivität»; nur Titel, Datum,
        Start- und Endzeit werden ausgefüllt. Jede Stufe verwendet die Standardtypen, ausser sie hat eigene Typen;
        eine Stufe aufklappen, um ihre Typen anzupassen.
      </p>
      <div class="type-lists">
        <div
          v-for="(key, listIndex) in typeListKeys"
          :key="key || '__standard'"
          class="type-list"
          :data-testid="key ? `type-list-${key}` : 'type-list-standard'"
        >
          <button
            type="button"
            class="type-list__toggle"
            :aria-expanded="openTypeLists.has(key)"
            :aria-controls="`type-list-body-${listIndex}`"
            @click="toggleTypeList(key)"
          >
            <ChevronDown v-if="openTypeLists.has(key)" :size="16" aria-hidden="true" />
            <ChevronRight v-else :size="16" aria-hidden="true" />
            <span class="type-list__title">
              <DepartmentBadge v-if="key" :department="key" />
              <template v-else>Standard für alle Stufen</template>
            </span>
            <span class="type-list__meta" :class="{ 'type-list__meta--own': key && typeListFor(key) }">{{ typeSummary(key) }}</span>
          </button>
          <div v-if="openTypeLists.has(key)" :id="`type-list-body-${listIndex}`" class="type-list__body">
            <label v-if="key" class="own-types-toggle">
              <input
                type="checkbox"
                :checked="typeListFor(key) !== null"
                data-testid="own-types"
                @change="setOwnTypes(key, ($event.target as HTMLInputElement).checked)"
              />
              Eigene Typen für diese Stufe
            </label>
            <p v-if="!typeListFor(key)" class="empty-hint">
              {{ key }} verwendet die Standardtypen. Mit «Eigene Typen für diese Stufe» erhält sie eine eigene Kopie,
              die sich unabhängig anpassen lässt.
            </p>
            <template v-else>
              <div class="table-wrap">
                <table class="plan-table settings-table" data-testid="types-table">
                  <thead><tr><th>Reihenfolge</th><th>Name</th><th>Suchbegriff</th><th>Start</th><th>Ende</th><th>Aktiv</th><th></th></tr></thead>
                  <tbody>
                    <tr v-for="(type, index) in typeListFor(key)!" :key="index">
                      <td class="nowrap">
                        <button type="button" class="icon-btn" :disabled="index === 0" aria-label="Nach oben" title="Nach oben" @click="moveType(typeListFor(key)!, index, -1)"><ArrowUp :size="14" aria-hidden="true" /></button>
                        <button type="button" class="icon-btn" :disabled="index === typeListFor(key)!.length - 1" aria-label="Nach unten" title="Nach unten" @click="moveType(typeListFor(key)!, index, 1)"><ArrowDown :size="14" aria-hidden="true" /></button>
                      </td>
                      <td><input v-model="type.name" class="form-input" aria-label="Name" /></td>
                      <td><input v-model="type.pattern" class="form-input" aria-label="Suchbegriff" /></td>
                      <td><input v-model="type.start_time" type="time" class="form-input" aria-label="Startzeit" /></td>
                      <td><input v-model="type.end_time" type="time" class="form-input" aria-label="Endzeit" /></td>
                      <td><input v-model="type.enabled" type="checkbox" aria-label="Aktiv" /></td>
                      <td><button type="button" class="btn-delete" @click="typeListFor(key)!.splice(index, 1)">Entfernen</button></td>
                    </tr>
                  </tbody>
                </table>
              </div>
              <button type="button" class="btn-add" @click="addType(typeListFor(key)!)">+ Aktivitätstyp hinzufügen</button>
            </template>
          </div>
        </div>
      </div>

      <h3>Stufen</h3>
      <p class="section-desc">
        Für eine Stufe wird eine Aktivität erstellt, wenn mindestens einer ihrer Codes in der Spalte «Wer?» steht.
        Bei Einträgen wie «Interessierte L» zählt das letzte Wort.
      </p>
      <div class="dept-mapping">
        <div v-for="department in departmentNames" :key="department" class="dept-mapping-row">
          <DepartmentBadge :department="department" />
          <div class="code-chips">
            <button
              v-for="entry in draft.legend.filter(l => l.code.trim())"
              :key="entry.code"
              type="button"
              class="code-chip"
              :class="{ 'code-chip--active': departmentCodes(department).includes(entry.code) }"
              :aria-pressed="departmentCodes(department).includes(entry.code)"
              :title="entry.label"
              @click="toggleDepartmentCode(department, entry.code)"
            >
              {{ entry.code }}
            </button>
          </div>
        </div>
      </div>

      <h3>Legende</h3>
      <p class="section-desc">Codes, die in der Spalte «Wer?» vorkommen. Die Legende in der Excel-Datei ist ein Bild und wird deshalb hier gepflegt.</p>
      <div class="table-wrap">
        <table class="plan-table settings-table">
          <thead><tr><th>Code</th><th>Bedeutung</th><th></th></tr></thead>
          <tbody>
            <tr v-for="(entry, index) in draft.legend" :key="index">
              <td><input :value="entry.code" class="form-input code-input" aria-label="Code" @input="renameLegendCode(index, ($event.target as HTMLInputElement).value)" /></td>
              <td><input v-model="entry.label" class="form-input" aria-label="Bedeutung" /></td>
              <td><button type="button" class="btn-delete" @click="removeLegendEntry(index)">Entfernen</button></td>
            </tr>
          </tbody>
        </table>
      </div>
      <button type="button" class="btn-add" @click="addLegendEntry">+ Code hinzufügen</button>

      <ErrorAlert :error="settingsError" />
      <div v-if="settingsSaved" class="notice notice--success" role="status">Einstellungen gespeichert.</div>
      <div class="import-actions">
        <button type="button" class="btn-primary" :disabled="savingSettings" @click="saveSettings">Einstellungen speichern</button>
        <button type="button" class="btn-cancel" :disabled="savingSettings" @click="openSettings">Änderungen verwerfen</button>
      </div>
    </section>

    <!-- Undo confirmation -->
    <div v-if="undoTarget" class="modal-backdrop" @click.self="undoTarget = null">
      <div class="modal modal--danger" role="dialog" aria-modal="true" aria-labelledby="undo-import-title">
        <h2 id="undo-import-title" class="modal-title modal-title--danger">Import rückgängig machen</h2>
        <p class="modal-warning">
          Alle <strong>{{ undoTarget.remaining_count }}</strong> Aktivitäten aus diesem Import
          ({{ formatTimestamp(undoTarget.created_at) }}<template v-if="undoTarget.file_name">, {{ undoTarget.file_name }}</template>)
          werden endgültig gelöscht, ohne Papierkorb.
        </p>
        <p v-if="undoTarget.published_count" class="modal-warning">
          Die {{ undoTarget.published_count }} veröffentlichten Events werden auch von der Website entfernt.
        </p>
        <p v-if="undoTarget.modified_count" class="modal-warning modal-warning--strong">
          {{ undoTarget.modified_count }} davon wurden seit dem Import bearbeitet oder gelöscht; diese Änderungen gehen ebenfalls verloren.
        </p>
        <div class="modal-actions">
          <button type="button" class="btn-danger" :disabled="undoing" data-testid="undo-confirm" @click="confirmUndo">Endgültig löschen</button>
          <button type="button" class="btn-cancel" :disabled="undoing" @click="undoTarget = null">Abbrechen</button>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>

.section-header h2 { font-size: 1.15rem; font-weight: 700; color: var(--text-primary); margin: 0 0 4px; }
.section-desc { font-size: 0.85rem; color: var(--text-muted); margin: 0 0 14px; }

.import-subnav { display: flex; flex-wrap: wrap; gap: 6px; margin-bottom: 18px; }
.subnav-btn {
  display: inline-flex; align-items: center; gap: 6px;
  padding: 6px 12px; border-radius: 999px;
  border: 1.5px solid var(--border-strong); background: var(--bg-surface);
  color: var(--text-secondary); font-size: 0.85rem; cursor: pointer;
}
.subnav-btn--active { border-color: var(--accent); background: var(--accent-bg); color: var(--accent); font-weight: 600; }

.import-section { display: flex; flex-direction: column; gap: 12px; }
.settings h3 { font-size: 1rem; margin: 14px 0 0; color: var(--text-primary); }

.upload-row { display: flex; flex-wrap: wrap; align-items: center; gap: 12px; }
.upload-btn { display: inline-flex; align-items: center; gap: 8px; cursor: pointer; }
.upload-btn--busy { opacity: 0.6; pointer-events: none; }
.visually-hidden { position: absolute; width: 1px; height: 1px; overflow: hidden; clip: rect(0 0 0 0); white-space: nowrap; }
.file-name { font-weight: 600; color: var(--text-primary); }
.muted { color: var(--text-muted); font-size: 0.82rem; }
.nowrap { white-space: nowrap; }

.plan-meta { display: flex; flex-wrap: wrap; justify-content: space-between; align-items: center; gap: 12px; font-size: 0.9rem; }
.year-field { display: inline-flex; align-items: center; gap: 8px; font-size: 0.82rem; color: var(--text-muted); }
.year-input { width: 90px; }

.plan-summary { display: flex; flex-wrap: wrap; align-items: center; gap: 10px; font-size: 0.95rem; }
.summary-chip { display: inline-flex; align-items: center; gap: 6px; font-weight: 600; }

.notice { margin: 0; padding: 10px 14px; border-radius: 8px; font-size: 0.86rem; }
.notice--success { background: var(--success-bg); color: var(--success-color); }
.notice--info { background: var(--accent-bg); color: var(--text-secondary); }
.notice--warning { background: var(--warning-bg); color: var(--warning-color); border: 1px solid var(--warning-border); }

.link-btn { background: none; border: none; padding: 0; color: var(--accent); text-decoration: underline; cursor: pointer; font: inherit; }
.skipped-toggle { align-self: flex-start; font-size: 0.85rem; }

.table-wrap { overflow-x: auto; background: var(--card-bg); border-radius: 10px; box-shadow: 0 1px 6px rgba(0, 0, 0, 0.06); }
.plan-table { width: 100%; border-collapse: collapse; font-size: 0.86rem; }
.plan-table th, .plan-table td { padding: 8px 10px; border-bottom: 1px solid var(--border); text-align: left; vertical-align: top; color: var(--text-primary); }
.plan-table th { font-size: 0.78rem; text-transform: uppercase; letter-spacing: 0.03em; color: var(--text-muted); background: var(--bg-elevated); }
.plan-table tfoot td { border-bottom: none; background: var(--bg-elevated); }
.plan-table--compact td { padding: 5px 10px; }
.dept-col { text-align: center !important; white-space: nowrap; }
.dept-col input[type='checkbox'] { width: 18px; height: 18px; cursor: pointer; }
.state { font-size: 0.78rem; }
.state--exists { color: var(--text-muted); font-style: italic; }
.state--none { color: var(--text-subtle); }
/* Not named in "Wer?": unticked by default, visibly secondary until picked. */
.dept-col input.manual-pick:not(:checked) { opacity: 0.45; }

.settings-table .form-input { width: 100%; min-width: 80px; }
.code-input { max-width: 110px; }
.form-input {
  padding: 6px 9px; border: 1.5px solid var(--input-border); border-radius: 6px;
  font-size: 0.88rem; background: var(--input-bg); color: var(--input-color); outline: none;
}
.form-input:focus { border-color: var(--accent); }
.icon-btn {
  display: inline-flex; align-items: center; justify-content: center; width: 26px; height: 26px; margin-right: 4px;
  border: 1.5px solid var(--border-strong); border-radius: 6px; background: var(--bg-surface); color: var(--text-secondary); cursor: pointer;
}
.icon-btn:disabled { opacity: 0.35; cursor: default; }
.type-lists { display: flex; flex-direction: column; gap: 8px; }
.type-list { background: var(--card-bg); border-radius: 10px; box-shadow: 0 1px 6px rgba(0, 0, 0, 0.06); }
.type-list__toggle {
  display: flex; align-items: center; gap: 10px; width: 100%; min-height: 44px; padding: 8px 14px;
  border: 0; background: transparent; color: var(--text-primary); font-size: 0.9rem; font-weight: 600;
  text-align: left; cursor: pointer; border-radius: 10px;
}
.type-list__toggle[aria-expanded='true'] { border-radius: 10px 10px 0 0; }
.type-list__toggle:hover { background: var(--bg-hover); }
.type-list__toggle:focus-visible { outline: none; box-shadow: var(--focus-ring); }
.type-list__title { flex: 1; min-width: 0; }
.type-list__meta { flex-shrink: 0; color: var(--text-muted); font-size: 0.8rem; font-weight: 400; }
.type-list__meta--own { color: var(--accent); font-weight: 600; }
.type-list__body { display: flex; flex-direction: column; gap: 10px; padding: 4px 14px 14px; }
.type-list__body .table-wrap { box-shadow: none; border: 1px solid var(--border); }
.own-types-toggle { display: inline-flex; align-items: center; gap: 8px; min-height: 32px; font-size: 0.88rem; color: var(--text-secondary); cursor: pointer; }
.own-types-toggle input { width: 18px; height: 18px; }
.cell-time { display: block; font-size: 0.75rem; }

.dept-mapping { display: flex; flex-direction: column; gap: 8px; }
.dept-mapping-row { display: flex; flex-wrap: wrap; align-items: center; gap: 12px; padding: 10px 14px; background: var(--card-bg); border-radius: 10px; box-shadow: 0 1px 6px rgba(0, 0, 0, 0.06); }
.dept-mapping-row > :first-child { min-width: 110px; }
.code-chips { display: flex; flex-wrap: wrap; gap: 6px; }
.code-chip {
  padding: 3px 10px; border-radius: 999px; border: 1.5px solid var(--border-strong);
  background: var(--bg-surface); color: var(--text-secondary); font-size: 0.82rem; cursor: pointer;
}
.code-chip--active { border-color: var(--accent); background: var(--accent); color: var(--btn-primary-color); font-weight: 600; }

.btn-delete {
  padding: 5px 12px; border-radius: 6px; border: 1.5px solid var(--error-border);
  background: var(--bg-surface); font-size: 0.82rem; cursor: pointer; color: var(--error-color);
}
.btn-delete:hover { background: var(--error-bg); }
.btn-add {
  align-self: stretch; padding: 9px 18px; border-radius: 8px; border: 1.5px dashed var(--border-strong);
  background: var(--bg-surface); font-size: 0.86rem; color: var(--text-muted); cursor: pointer;
}
.btn-small { display: inline-flex; align-items: center; gap: 6px; padding: 5px 12px; font-size: 0.82rem; }

.import-actions { display: flex; flex-wrap: wrap; gap: 10px; margin-top: 4px; }
.empty-hint { color: var(--text-muted); font-size: 0.88rem; }
.modal-warning--strong { color: var(--error-color); font-weight: 600; }

.publish-option { display: flex; flex-direction: column; gap: 6px; padding: 12px 14px; border-radius: 10px; background: var(--card-bg); box-shadow: 0 1px 6px rgba(0, 0, 0, 0.06); }
.publish-option p { margin: 0; }
.publish-label { display: inline-flex; align-items: center; gap: 8px; font-weight: 600; color: var(--text-primary); cursor: pointer; }
.publish-label--disabled { color: var(--text-muted); cursor: default; }
.publish-label input { width: 18px; height: 18px; }
.sync-running { display: inline-flex; align-items: center; gap: 5px; color: var(--accent); }
</style>
