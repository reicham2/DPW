<template>
  <section class="picasso-card">
    <div class="picasso-toolbar">
      <h2 class="picasso-title">Grobprogramm</h2>
      <select v-if="periods.length > 1" v-model="periodId" class="picasso-period" aria-label="Lagerabschnitt">
        <option v-for="p in periods" :key="p.id" :value="p.id">{{ p.description || 'Lagerabschnitt' }} ({{ formatDateRange(p.start_date, p.end_date) }})</option>
      </select>
      <span v-else-if="period" class="picasso-period-label">{{ period.description }}</span>
      <div class="picasso-actions">
        <button
          v-if="canEdit"
          type="button"
          class="btn-secondary"
          data-tour="camp-picasso-lock"
          :aria-pressed="!locked"
          :title="locked ? 'Bearbeiten: Blöcke verschieben, Beginn und Ende ziehen, neue Blöcke durch Klick erstellen' : 'Bearbeiten beenden'"
          @click="locked = !locked"
        >
          <component :is="locked ? Lock : LockOpen" :size="15" aria-hidden="true" />
          {{ locked ? 'Bearbeiten' : 'Fertig' }}
        </button>
        <button v-if="canEdit" type="button" class="btn-primary" @click="openNew(0, 8 * 60)">
          <Plus :size="15" aria-hidden="true" /> Block
        </button>
      </div>
    </div>
    <p v-if="canEdit && !locked" class="picasso-hint">Ziehe in einem Tag über die gewünschte Zeit (oder klicke für eine Stunde), gib den Titel ein und drücke Enter. Ziehe Blöcke zum Verschieben, am oberen oder unteren Rand änderst du Beginn und Ende.</p>
    <p v-if="!period" class="empty">Noch kein Lagerabschnitt. Lege ihn in den Einstellungen an.</p>

    <div v-else ref="scroller" class="picasso-scroll">
      <div class="picasso-grid" :style="{ '--days': days.length }">
        <div class="picasso-corner" />
        <div v-for="d in days" :key="`h${d.offset}`" class="picasso-dayhead" :class="{ 'picasso-dayhead--today': d.date === today }">
          <div class="picasso-dayhead-date"><strong>{{ d.number }}.</strong> {{ formatDayLabel(d.date) }}</div>
          <button
            type="button"
            class="picasso-dayresp"
            :disabled="!canEdit"
            :title="canEdit ? 'Tagesverantwortliche bearbeiten' : 'Tagesverantwortliche'"
            @click="openDayResp(d.offset)"
          >
            <template v-if="d.responsibles.length">
              <span v-for="m in d.responsibles" :key="m.user_id" class="picasso-chip" :style="{ background: m.avatar_color, color: contrastText(m.avatar_color) }">{{ m.display_name }}</span>
            </template>
            <span v-else class="picasso-dayresp-empty">{{ canEdit ? '+ Tagesverantwortung' : '–' }}</span>
          </button>
        </div>

        <div class="picasso-times">
          <div v-for="h in 24" :key="h" class="picasso-time" :style="{ height: `${60 * PX}px` }">{{ String(h - 1).padStart(2, '0') }}:00</div>
        </div>
        <div
          v-for="d in days"
          :key="`c${d.offset}`"
          class="picasso-day"
          :class="{ 'picasso-day--editable': canEdit && !locked }"
          :style="{ height: `${1440 * PX}px` }"
          @pointerdown.self="onDayPointerDown($event, d.offset)"
        >
          <!-- Drafted block (like Google Calendar): drag a time range, type the title, Enter. -->
          <div
            v-if="draft && draft.day === d.offset"
            class="picasso-block picasso-draft"
            :style="draftStyle"
            @pointerdown.stop
          >
            <div class="picasso-draft-time">{{ formatClock(draft.start) }}–{{ formatClock(draft.end) }}</div>
            <template v-if="!draft.selecting">
              <input
                ref="draftInput"
                v-model="draft.title"
                class="picasso-draft-input"
                placeholder="Titel"
                maxlength="200"
                aria-label="Titel des neuen Blocks"
                @keydown.enter.prevent="saveDraft"
                @keydown.esc.prevent="draft = null"
              />
              <select v-model="draft.categoryId" class="picasso-draft-select" aria-label="Blockart">
                <option v-for="c in sortedCategories" :key="c.id" :value="c.id">{{ c.short }} · {{ c.name }}</option>
              </select>
              <div class="picasso-draft-actions">
                <button type="button" class="picasso-draft-save" :disabled="!draft.title.trim() || draft.saving" @click="saveDraft">Speichern</button>
                <button type="button" class="picasso-draft-cancel" aria-label="Abbrechen" @click="draft = null">✕</button>
              </div>
            </template>
          </div>
          <div
            v-for="b in blocksByDay.get(d.offset) ?? []"
            :key="b.id"
            class="picasso-block"
            :class="{ 'picasso-block--drag': drag?.id === b.id, 'picasso-block--movable': canEdit && !locked, 'picasso-block--new': b.activity.id === lastCreatedId }"
            :style="blockStyle(b)"
            role="button"
            tabindex="0"
            :aria-label="`${b.number} ${b.category?.short ?? ''}: ${b.activity.title}, ${formatClock(b.start)}–${formatClock(b.end)}`"
            @pointerdown="onPointerDown($event, b, 'move')"
            @keydown.enter="openActivity(b.activity.id)"
          >
            <div class="picasso-block-title">
              {{ b.number ? `${b.number} ` : '' }}{{ b.category?.short }}: {{ b.activity.title }}
            </div>
            <div v-if="b.end - b.start >= 45" class="picasso-block-meta">
              <span v-if="b.activity.location">{{ b.activity.location }}</span>
              <span v-if="b.responsibles">{{ b.responsibles }}</span>
            </div>
            <template v-if="canEdit && !locked">
              <div class="picasso-block-resize picasso-block-resize--start" title="Beginn ziehen" @pointerdown.stop="onPointerDown($event, b, 'resize-start')" />
              <div class="picasso-block-resize picasso-block-resize--end" title="Ende ziehen" @pointerdown.stop="onPointerDown($event, b, 'resize')" />
            </template>
          </div>
        </div>
      </div>
    </div>
    <ErrorAlert :error="error" />
  </section>

  <CampNewActivityDialog
    v-if="newSlot && period"
    :period="period"
    :day-offset="newSlot.day"
    :start="newSlot.start"
    @close="newSlot = null"
    @created="onCreated"
  />

  <div v-if="dayRespDay !== null" class="modal-backdrop" @click.self="dayRespDay = null">
    <div class="modal" role="dialog" aria-modal="true" aria-labelledby="dayresp-title">
      <h2 id="dayresp-title" class="modal-title">Tagesverantwortliche</h2>
      <p class="modal-desc">{{ days[dayRespDay]?.number }}. Tag, {{ days[dayRespDay] ? formatDayLabel(days[dayRespDay].date, true) : '' }}</p>
      <label v-for="m in camp?.members ?? []" :key="m.user_id" class="form-check">
        <input v-model="dayRespSelection" type="checkbox" :value="m.user_id" />
        <span>{{ m.display_name }}</span>
      </label>
      <ErrorAlert :error="dayRespError" />
      <div class="modal-actions">
        <button type="button" class="btn-cancel" @click="dayRespDay = null">Abbrechen</button>
        <button type="button" class="btn-primary" :disabled="dayRespSaving" @click="saveDayResp">{{ dayRespSaving ? 'Speichern…' : 'Speichern' }}</button>
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, nextTick, onMounted, onUnmounted, ref, watch } from 'vue'
import { useRouter } from 'vue-router'
import { Lock, LockOpen, Plus } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import CampNewActivityDialog from './CampNewActivityDialog.vue'
import type { CampActivity, CampCategory } from '../../types'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { formatApiError } from '../../composables/useApi'
import {
  MINUTES_PER_DAY,
  campDayNumber,
  formatClock,
  formatDateRange,
  formatDayLabel,
  layoutDay,
  periodDayCount,
  periodDayDate,
  snapMinutes,
} from '../../utils/campProgram'
import { contrastText } from '../../utils/campLabels'

/** Pixels per minute in the week grid. */
const PX = 0.8

interface Block {
  id: string
  start: number // minutes within the day
  end: number
  day: number
  activity: CampActivity
  category: CampCategory | undefined
  number: string
  responsibles: string
}

const router = useRouter()
const { current: camp, createResource, updateResource, setDayResponsibles } = useCamps()
const { canEdit, periods, categoryById, memberById, activityById, numbers } = useCampLookups()

const periodId = ref('')
const locked = ref(true)
const error = ref<string | null>(null)
const scroller = ref<HTMLElement | null>(null)
const today = new Date().toISOString().slice(0, 10)

const period = computed(() => periods.value.find((p) => p.id === periodId.value) ?? periods.value[0])

watch(periods, (list) => {
  if (list.some((p) => p.id === periodId.value)) return
  // Today's period, otherwise the one with the most program.
  const count = (id: string) => camp.value?.schedule_entries.filter((e) => e.period_id === id).length ?? 0
  const busiest = [...list].sort((a, b) => count(b.id) - count(a.id))[0]
  periodId.value = (list.find((p) => p.start_date <= today && today <= p.end_date) ?? busiest)?.id ?? ''
}, { immediate: true })

const days = computed(() => {
  const p = period.value
  if (!p || !camp.value) return []
  const resp = camp.value.day_responsibles.filter((r) => r.period_id === p.id)
  return Array.from({ length: periodDayCount(p) }, (_, offset) => ({
    offset,
    date: periodDayDate(p, offset),
    number: campDayNumber(periods.value, p.id, offset),
    responsibles: resp.filter((r) => r.day_offset === offset).map((r) => memberById.value.get(r.user_id)).filter((m) => !!m),
  }))
})

// Drag state: preview offsets while a block is moved or resized.
type DragMode = 'move' | 'resize' | 'resize-start'
const drag = ref<{ id: string; mode: DragMode; canMove: boolean; x: number; y: number; start: number; end: number; newStart: number; newEnd: number; moved: boolean; colWidth: number } | null>(null)

const blocksByDay = computed(() => {
  const map = new Map<number, (Block & { column: number; columns: number })[]>()
  const p = period.value
  if (!p || !camp.value) return map
  const dayCount = periodDayCount(p)
  const raw: Block[] = []
  for (const e of camp.value.schedule_entries) {
    if (e.period_id !== p.id) continue
    const activity = activityById.value.get(e.activity_id)
    if (!activity) continue
    const start = drag.value?.id === e.id ? drag.value.newStart : e.start_offset
    const end = drag.value?.id === e.id ? drag.value.newEnd : e.end_offset
    const day = Math.floor(start / MINUTES_PER_DAY)
    if (day >= dayCount) continue
    raw.push({
      id: e.id,
      day,
      start: start - day * MINUTES_PER_DAY,
      end: Math.min(end - day * MINUTES_PER_DAY, MINUTES_PER_DAY),
      activity,
      category: categoryById.value.get(activity.category_id),
      number: numbers.value.get(e.id) ?? '',
      responsibles: activity.responsible_ids.map((id) => memberById.value.get(id)?.display_name).filter(Boolean).join(', '),
    })
  }
  for (let d = 0; d < dayCount; d++) {
    const laid = layoutDay(raw.filter((b) => b.day === d))
    map.set(d, laid.map((l) => ({ ...l.entry, column: l.column, columns: l.columns })))
  }
  return map
})

function blockStyle(b: Block & { column: number; columns: number }) {
  const color = b.category?.color ?? '#90b7e4'
  return {
    top: `${b.start * PX}px`,
    height: `${Math.max(14, (b.end - b.start) * PX - 2)}px`,
    left: `calc(${(100 / b.columns) * b.column}% + 2px)`,
    width: `calc(${100 / b.columns}% - 4px)`,
    background: color,
    color: contrastText(color),
  }
}

function openActivity(id: string) {
  if (camp.value) void router.push(`/camp/${camp.value.camp.id}/activity/${id}`)
}

// ── Create ───────────────────────────────────────────────────────────────────
const newSlot = ref<{ day: number; start: number } | null>(null)
function openNew(day: number, start: number) {
  newSlot.value = { day, start }
}
// ── Quick create, like Google Calendar ─────────────────────────────────────
// In edit mode, press in an empty spot and drag to choose the time (a plain
// click takes one hour). The new block appears in place with a title field;
// Enter saves it without leaving the program.
interface Draft {
  day: number
  anchor: number
  start: number
  end: number
  selecting: boolean
  title: string
  categoryId: string
  saving: boolean
  colTop: number
}
const draft = ref<Draft | null>(null)
const draftInput = ref<HTMLInputElement[] | HTMLInputElement | null>(null)
const sortedCategories = computed(() => [...(camp.value?.categories ?? [])].sort((a, b) => a.position - b.position))
const lastCategoryId = ref('')
const draftStyle = computed(() => {
  const d = draft.value
  const cat = d ? categoryById.value.get(d.categoryId) : undefined
  return d
    ? {
        top: `${d.start * PX}px`,
        height: `${Math.max(d.selecting ? 14 : 96, (d.end - d.start) * PX - 2)}px`,
        left: '2px',
        width: 'calc(100% - 4px)',
        background: cat?.color ?? 'var(--accent)',
        color: contrastText(cat?.color ?? '#4f8cff'),
      }
    : {}
})
function defaultCategoryId(): string {
  const list = sortedCategories.value
  if (list.some((c) => c.id === lastCategoryId.value)) return lastCategoryId.value
  // Meals rarely get drawn by hand; prefer the first other category.
  return (list.find((c) => c.numbering_style !== '-') ?? list[0])?.id ?? ''
}
function minutesAt(e: PointerEvent, colTop: number): number {
  return Math.max(0, Math.min(MINUTES_PER_DAY, snapMinutes((e.clientY - colTop) / PX, 15)))
}
function onDayPointerDown(e: PointerEvent, day: number) {
  if (e.button !== 0 || !canEdit.value || locked.value) return
  e.preventDefault()
  const colTop = (e.currentTarget as HTMLElement).getBoundingClientRect().top
  const anchor = Math.min(minutesAt(e, colTop), MINUTES_PER_DAY - 15)
  draft.value = {
    day, anchor, start: anchor, end: anchor + 15, selecting: true,
    title: '', categoryId: defaultCategoryId(), saving: false, colTop,
  }
  window.addEventListener('pointermove', onDraftMove)
  window.addEventListener('pointerup', onDraftUp, { once: true })
}
function onDraftMove(e: PointerEvent) {
  const d = draft.value
  if (!d?.selecting) return
  const m = minutesAt(e, d.colTop)
  d.start = Math.min(d.anchor, m)
  d.end = Math.max(d.anchor + 15, m)
}
async function onDraftUp() {
  window.removeEventListener('pointermove', onDraftMove)
  const d = draft.value
  if (!d) return
  // A plain click (no drag) takes one hour, like a calendar.
  if (d.end - d.start <= 15 && d.start === d.anchor) d.end = Math.min(MINUTES_PER_DAY, d.start + 60)
  d.selecting = false
  await nextTick()
  const input = Array.isArray(draftInput.value) ? draftInput.value[0] : draftInput.value
  input?.focus()
}
async function saveDraft() {
  const d = draft.value
  if (!d || !period.value || !d.title.trim() || d.saving) return
  d.saving = true
  try {
    error.value = null
    const activity = await createResource<CampActivity>('activities', {
      title: d.title.trim(),
      category_id: d.categoryId,
      period_id: period.value.id,
      start_offset: d.day * MINUTES_PER_DAY + d.start,
      end_offset: d.day * MINUTES_PER_DAY + d.end,
    })
    lastCategoryId.value = d.categoryId
    draft.value = null
    onCreated(activity.id)
  } catch (e) {
    error.value = formatApiError(e)
    if (draft.value) draft.value.saving = false
  }
}
watch(locked, (l) => {
  if (l) draft.value = null
})
// After creating, stay on the program and briefly highlight the new block.
const lastCreatedId = ref<string | null>(null)
let highlightTimer: ReturnType<typeof setTimeout> | undefined
function onCreated(activityId: string) {
  newSlot.value = null
  lastCreatedId.value = activityId
  clearTimeout(highlightTimer)
  highlightTimer = setTimeout(() => (lastCreatedId.value = null), 2500)
}

// ── Drag & resize ────────────────────────────────────────────────────────────
// Blocks are moved and resized only in edit mode («Bearbeiten»); otherwise a
// click opens the block.
function onPointerDown(e: PointerEvent, b: Block, mode: DragMode) {
  if (e.button !== 0) return
  const entry = camp.value?.schedule_entries.find((x) => x.id === b.id)
  if (!entry) return
  const col = (e.currentTarget as HTMLElement).closest('.picasso-day') as HTMLElement | null
  drag.value = {
    id: b.id,
    mode,
    canMove: canEdit.value && !locked.value,
    x: e.clientX,
    y: e.clientY,
    start: entry.start_offset,
    end: entry.end_offset,
    newStart: entry.start_offset,
    newEnd: entry.end_offset,
    moved: false,
    colWidth: col?.getBoundingClientRect().width ?? 120,
  }
  window.addEventListener('pointermove', onPointerMove)
  window.addEventListener('pointerup', onPointerUp, { once: true })
}

function onPointerMove(e: PointerEvent) {
  const d = drag.value
  if (!d || !period.value) return
  const dx = e.clientX - d.x
  const dy = e.clientY - d.y
  if (!d.moved && Math.hypot(dx, dy) < 5) return
  if (!d.canMove) return
  d.moved = true
  const total = periodDayCount(period.value) * MINUTES_PER_DAY
  const minutes = snapMinutes(dy / PX, 15)
  if (d.mode === 'resize') {
    d.newStart = d.start
    d.newEnd = Math.min(total, Math.max(d.start + 15, d.end + minutes))
  } else if (d.mode === 'resize-start') {
    d.newEnd = d.end
    d.newStart = Math.max(0, Math.min(d.end - 15, d.start + minutes))
  } else {
    const dayShift = Math.round(dx / d.colWidth) * MINUTES_PER_DAY
    const length = d.end - d.start
    const start = Math.min(total - length, Math.max(0, d.start + minutes + dayShift))
    d.newStart = start
    d.newEnd = start + length
  }
}

async function onPointerUp() {
  window.removeEventListener('pointermove', onPointerMove)
  const d = drag.value
  if (!d) return
  if (!d.moved) {
    drag.value = null
    const entry = camp.value?.schedule_entries.find((x) => x.id === d.id)
    if (entry) openActivity(entry.activity_id)
    return
  }
  if (d.newStart === d.start && d.newEnd === d.end) {
    drag.value = null
    return
  }
  try {
    error.value = null
    await updateResource('schedule-entries', d.id, { start_offset: d.newStart, end_offset: d.newEnd })
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    drag.value = null
  }
}

// ── Day responsibles ─────────────────────────────────────────────────────────
const dayRespDay = ref<number | null>(null)
const dayRespSelection = ref<string[]>([])
const dayRespSaving = ref(false)
const dayRespError = ref<string | null>(null)
function openDayResp(day: number) {
  if (!canEdit.value) return
  dayRespDay.value = day
  dayRespError.value = null
  dayRespSelection.value = days.value[day]?.responsibles.map((m) => m!.user_id) ?? []
}
async function saveDayResp() {
  if (dayRespDay.value === null || !period.value) return
  dayRespSaving.value = true
  try {
    await setDayResponsibles(period.value.id, dayRespDay.value, dayRespSelection.value)
    dayRespDay.value = null
  } catch (e) {
    dayRespError.value = formatApiError(e)
  } finally {
    dayRespSaving.value = false
  }
}

function onKey(e: KeyboardEvent) {
  if (e.key === 'Escape') dayRespDay.value = null
}
onMounted(async () => {
  document.addEventListener('keydown', onKey)
  await nextTick()
  if (scroller.value) scroller.value.scrollTop = (6 * 60 + 45) * PX
})
onUnmounted(() => {
  document.removeEventListener('keydown', onKey)
  window.removeEventListener('pointermove', onPointerMove)
  window.removeEventListener('pointermove', onDraftMove)
  clearTimeout(highlightTimer)
})
</script>

<style scoped>
.picasso-card {
  background: var(--card-bg);
  border: 1px solid var(--card-border);
  border-radius: 10px;
  box-shadow: var(--card-shadow);
  padding: 14px;
}
.picasso-toolbar {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
  margin-bottom: 10px;
}
.picasso-title {
  font-size: 1.1rem;
  font-weight: 700;
}
.picasso-period {
  padding: 6px 10px;
  border: 1px solid var(--input-border);
  border-radius: 8px;
  background: var(--input-bg);
  color: var(--input-color);
}
.picasso-period-label {
  color: var(--text-muted);
}
.picasso-actions {
  margin-left: auto;
  display: flex;
  gap: 8px;
}
.picasso-actions button {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}
.picasso-hint {
  font-size: 0.85rem;
  color: var(--text-muted);
  margin-bottom: 8px;
}
.picasso-scroll {
  overflow: auto;
  max-height: 72vh;
  border: 1px solid var(--border);
  border-radius: 8px;
}
.picasso-grid {
  display: grid;
  grid-template-columns: 52px repeat(var(--days), minmax(118px, 1fr));
  position: relative;
}
.picasso-corner,
.picasso-dayhead {
  position: sticky;
  top: 0;
  z-index: 3;
  background: var(--bg-elevated);
  border-bottom: 1px solid var(--border);
}
.picasso-corner {
  left: 0;
  z-index: 4;
}
.picasso-dayhead {
  padding: 6px 6px 8px;
  border-left: 1px solid var(--border);
  text-align: center;
  font-size: 0.82rem;
  min-width: 0;
}
.picasso-dayhead--today {
  background: var(--accent-bg);
}
.picasso-dayhead-date {
  white-space: nowrap;
}
.picasso-dayresp {
  display: flex;
  flex-wrap: wrap;
  justify-content: center;
  gap: 3px;
  margin-top: 4px;
  width: 100%;
  min-height: 22px;
  border: none;
  background: none;
  cursor: pointer;
  padding: 0;
}
.picasso-dayresp:disabled {
  cursor: default;
}
.picasso-dayresp-empty {
  font-size: 0.75rem;
  color: var(--text-subtle);
}
.picasso-chip {
  border-radius: 999px;
  padding: 1px 8px;
  font-size: 0.72rem;
  font-weight: 600;
  max-width: 100%;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.picasso-times {
  position: sticky;
  left: 0;
  z-index: 2;
  background: var(--bg-surface);
  border-right: 1px solid var(--border);
}
.picasso-time {
  font-size: 0.7rem;
  color: var(--text-subtle);
  text-align: right;
  padding-right: 6px;
  transform: translateY(-6px);
  box-sizing: border-box;
}
.picasso-day {
  position: relative;
  border-left: 1px solid var(--border);
  background-image: linear-gradient(to bottom, var(--border) 1px, transparent 1px);
  background-size: 100% 48px;
}
.picasso-day--editable {
  cursor: crosshair;
  touch-action: none;
  user-select: none;
}
.picasso-draft {
  z-index: 6;
  display: flex;
  flex-direction: column;
  gap: 3px;
  box-shadow: 0 4px 14px rgba(0, 0, 0, 0.25);
  cursor: default;
}
.picasso-draft-time {
  font-weight: 700;
}
.picasso-draft-input,
.picasso-draft-select {
  width: 100%;
  min-width: 0;
  padding: 2px 4px;
  border: 1px solid rgba(0, 0, 0, 0.2);
  border-radius: 4px;
  background: #fff;
  color: #111;
  font-size: 0.78rem;
}
.picasso-draft-actions {
  display: flex;
  gap: 4px;
}
.picasso-draft-save,
.picasso-draft-cancel {
  padding: 2px 6px;
  border: none;
  border-radius: 4px;
  background: rgba(0, 0, 0, 0.75);
  color: #fff;
  font-size: 0.74rem;
  cursor: pointer;
}
.picasso-draft-save {
  flex: 1;
}
.picasso-draft-save:disabled {
  opacity: 0.5;
  cursor: default;
}
.picasso-block {
  position: absolute;
  border-radius: 5px;
  padding: 2px 5px;
  font-size: 0.74rem;
  line-height: 1.25;
  overflow: hidden;
  cursor: pointer;
  box-shadow: 0 1px 2px rgba(0, 0, 0, 0.15);
  user-select: none;
  touch-action: auto;
}
.picasso-block--movable {
  cursor: grab;
  touch-action: none;
}
.picasso-block--new {
  z-index: 4;
  outline: 2px solid var(--accent);
  outline-offset: 1px;
}
.picasso-block--drag {
  opacity: 0.85;
  z-index: 5;
  outline: 2px solid var(--accent);
}
.picasso-block:focus-visible {
  outline: 2px solid var(--focus-border);
}
.picasso-block-title {
  font-weight: 700;
}
.picasso-block-meta {
  display: flex;
  flex-direction: column;
  opacity: 0.85;
}
.picasso-block-resize {
  position: absolute;
  left: 0;
  right: 0;
  height: 8px;
  cursor: ns-resize;
}
.picasso-block-resize::after {
  content: '';
  position: absolute;
  left: 50%;
  width: 22px;
  height: 3px;
  margin-left: -11px;
  border-radius: 2px;
  background: currentColor;
  opacity: 0.45;
}
.picasso-block-resize--start {
  top: 0;
}
.picasso-block-resize--start::after {
  top: 2px;
}
.picasso-block-resize--end {
  bottom: 0;
}
.picasso-block-resize--end::after {
  bottom: 2px;
}
</style>
