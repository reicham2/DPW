<template>
  <div class="modal-backdrop" @click.self="emit('close')">
    <form class="modal modal--wide" role="dialog" aria-modal="true" aria-labelledby="camp-new-activity-title" @submit.prevent="create">
      <h2 id="camp-new-activity-title" class="modal-title">Neuer Block</h2>
      <div class="form-group">
        <label for="cna-title">Titel <span class="required">*</span></label>
        <input id="cna-title" ref="titleInput" v-model="title" required maxlength="200" placeholder="z. B. Geländespiel" />
      </div>
      <div class="form-group">
        <label for="cna-cat">Blockart <span class="required">*</span></label>
        <select id="cna-cat" v-model="categoryId" required>
          <option v-for="c in camp?.categories ?? []" :key="c.id" :value="c.id">{{ c.short }}: {{ c.name }}</option>
        </select>
      </div>
      <div class="form-row form-row--3">
        <div class="form-group">
          <label for="cna-day">Tag</label>
          <select id="cna-day" v-model.number="day">
            <option v-for="d in dayOptions" :key="d.offset" :value="d.offset">{{ d.label }}</option>
          </select>
        </div>
        <div class="form-group">
          <label for="cna-start">Von</label>
          <input id="cna-start" v-model="startTime" type="time" step="900" required />
        </div>
        <div class="form-group">
          <label for="cna-end">Bis</label>
          <input id="cna-end" v-model="endTime" type="time" step="900" required />
        </div>
      </div>
      <div class="form-group">
        <label for="cna-loc">Ort</label>
        <input id="cna-loc" v-model="location" maxlength="200" list="cna-locations" />
        <datalist id="cna-locations">
          <option v-for="l in locations" :key="l" :value="l" />
        </datalist>
      </div>
      <ErrorAlert :error="error" />
      <div class="modal-actions">
        <button type="button" class="btn-cancel" @click="emit('close')">Abbrechen</button>
        <button type="submit" class="btn-primary" :disabled="busy">{{ busy ? 'Erstellen…' : 'Erstellen' }}</button>
      </div>
    </form>
  </div>
</template>

<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref } from 'vue'
import ErrorAlert from '../ErrorAlert.vue'
import type { CampActivity, CampPeriod } from '../../types'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { apiFetch, formatApiError } from '../../composables/useApi'
import { MINUTES_PER_DAY, campDayNumber, formatClock, formatDayLabel, parseClock, periodDayCount, periodDayDate } from '../../utils/campProgram'

const props = defineProps<{ period: CampPeriod; dayOffset: number; start: number }>()
const emit = defineEmits<{ close: []; created: [activityId: string] }>()

const { current: camp, createResource } = useCamps()
const { periods } = useCampLookups()

const title = ref('')
const categoryId = ref(camp.value?.categories.find((c) => c.numbering_style !== '-')?.id ?? camp.value?.categories[0]?.id ?? '')
const day = ref(props.dayOffset)
const startTime = ref(formatClock(props.start))
const endTime = ref(formatClock(Math.min(props.start + 60, MINUTES_PER_DAY - 1)))
const location = ref('')
const busy = ref(false)
const error = ref<string | null>(null)
const titleInput = ref<HTMLInputElement | null>(null)
const locations = ref<string[]>([])

const dayOptions = computed(() =>
  Array.from({ length: periodDayCount(props.period) }, (_, offset) => ({
    offset,
    label: `${campDayNumber(periods.value, props.period.id, offset)}. ${formatDayLabel(periodDayDate(props.period, offset))}`,
  })),
)

async function create() {
  const s = parseClock(startTime.value)
  let e = parseClock(endTime.value)
  if (s === null || e === null) {
    error.value = 'Bitte Beginn und Ende angeben.'
    return
  }
  if (e <= s) e += MINUTES_PER_DAY // ends after midnight
  busy.value = true
  error.value = null
  try {
    const activity = await createResource<CampActivity>('activities', {
      title: title.value,
      category_id: categoryId.value,
      location: location.value,
      period_id: props.period.id,
      start_offset: day.value * MINUTES_PER_DAY + s,
      end_offset: day.value * MINUTES_PER_DAY + e,
    })
    emit('created', activity.id)
  } catch (err) {
    error.value = formatApiError(err)
  } finally {
    busy.value = false
  }
}

function onKey(e: KeyboardEvent) {
  if (e.key === 'Escape') emit('close')
}
onMounted(async () => {
  document.addEventListener('keydown', onKey)
  titleInput.value?.focus()
  // Reuse DPWeb's predefined locations as suggestions.
  try {
    const res = await apiFetch('/api/locations')
    if (res.ok) {
      const data = await res.json()
      locations.value = Array.isArray(data) ? data.map((l: unknown) => (typeof l === 'string' ? l : (l as { name?: string }).name ?? '')).filter(Boolean) : []
    }
  } catch {
    /* suggestions are optional */
  }
})
onUnmounted(() => document.removeEventListener('keydown', onKey))
</script>
