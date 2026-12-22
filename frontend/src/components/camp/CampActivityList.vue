<template>
  <section class="camp-panel">
    <div class="list-filters">
      <button type="button" class="btn-toggle" :class="{ 'btn-toggle--active': onlyMine }" :aria-pressed="onlyMine" @click="onlyMine = !onlyMine">
        Nur meine Blöcke <span class="list-badge">{{ myCount }}</span>
      </button>
      <select v-model="categoryFilter" aria-label="Blockart filtern">
        <option value="">Alle Blockarten</option>
        <option v-for="c in camp?.categories ?? []" :key="c.id" :value="c.id">{{ c.short }}: {{ c.name }}</option>
      </select>
      <select v-model="labelFilter" aria-label="Status filtern">
        <option value="">Alle Status</option>
        <option value="none">Ohne Status</option>
        <option v-for="l in camp?.progress_labels ?? []" :key="l.id" :value="l.id">{{ l.title }}</option>
      </select>
    </div>

    <p v-if="!groups.length" class="empty">Keine Blöcke{{ filtered ? ' für diesen Filter' : '. Erstelle Blöcke im Programm.' }}</p>
    <div v-for="g in groups" :key="g.period.id">
      <h3 class="list-period">{{ g.period.description || 'Lagerabschnitt' }}</h3>
      <div v-for="d in g.days" :key="d.offset" class="list-day">
        <div class="list-day-head">
          <span><strong>{{ d.number }}.</strong> {{ formatDayLabel(d.date, true) }}</span>
          <span class="list-day-resp">{{ d.responsibles }}</span>
        </div>
        <router-link v-for="r in d.rows" :key="r.entry.id" :to="`/camp/${camp?.camp.id}/activity/${r.activity.id}`" class="list-row">
          <span class="list-no">{{ numbers.get(r.entry.id) }}</span>
          <span class="list-cat" :style="{ background: r.category?.color, color: contrastText(r.category?.color ?? '#ffffff') }">{{ r.category?.short }}</span>
          <span class="list-time">{{ formatClock(r.entry.start_offset) }}<small>{{ formatDuration(r.entry.end_offset - r.entry.start_offset) }}</small></span>
          <span class="list-title">
            {{ r.activity.title }}
            <small v-if="r.label" class="list-label">{{ r.label }}</small>
            <small v-if="r.activity.location" class="list-loc">{{ r.activity.location }}</small>
          </span>
          <span class="list-resp">{{ r.responsibles }}</span>
        </router-link>
      </div>
    </div>
  </section>
</template>

<script setup lang="ts">
import { computed, ref } from 'vue'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { user } from '../../composables/useAuth'
import { MINUTES_PER_DAY, campDayNumber, formatClock, formatDayLabel, formatDuration, periodDayDate } from '../../utils/campProgram'
import { contrastText } from '../../utils/campLabels'

const { current: camp } = useCamps()
const { periods, categoryById, memberById, activityById, labelById, numbers } = useCampLookups()

const onlyMine = ref(false)
const categoryFilter = ref('')
const labelFilter = ref('')
const filtered = computed(() => onlyMine.value || !!categoryFilter.value || !!labelFilter.value)

const myCount = computed(() => (camp.value?.activities ?? []).filter((a) => a.responsible_ids.includes(user.value?.id ?? '')).length)

const groups = computed(() => {
  const c = camp.value
  if (!c) return []
  return periods.value
    .map((period) => {
      const rows = c.schedule_entries
        .filter((e) => e.period_id === period.id)
        .map((entry) => {
          const activity = activityById.value.get(entry.activity_id)!
          return {
            entry,
            activity,
            category: activity ? categoryById.value.get(activity.category_id) : undefined,
            label: activity?.progress_label_id ? labelById.value.get(activity.progress_label_id)?.title : '',
            responsibles: activity?.responsible_ids.map((id) => memberById.value.get(id)?.display_name).filter(Boolean).join(', ') ?? '',
          }
        })
        .filter((r) => r.activity)
        .filter((r) => !onlyMine.value || r.activity.responsible_ids.includes(user.value?.id ?? ''))
        .filter((r) => !categoryFilter.value || r.activity.category_id === categoryFilter.value)
        .filter((r) => !labelFilter.value || (labelFilter.value === 'none' ? !r.activity.progress_label_id : r.activity.progress_label_id === labelFilter.value))
        .sort((a, b) => a.entry.start_offset - b.entry.start_offset)
      const byDay = new Map<number, typeof rows>()
      for (const r of rows) {
        const day = Math.floor(r.entry.start_offset / MINUTES_PER_DAY)
        if (!byDay.has(day)) byDay.set(day, [])
        byDay.get(day)!.push(r)
      }
      const days = [...byDay.entries()].sort((a, b) => a[0] - b[0]).map(([offset, dayRows]) => ({
        offset,
        rows: dayRows,
        date: periodDayDate(period, offset),
        number: campDayNumber(periods.value, period.id, offset),
        responsibles: c.day_responsibles
          .filter((r) => r.period_id === period.id && r.day_offset === offset)
          .map((r) => memberById.value.get(r.user_id)?.display_name)
          .filter(Boolean)
          .join(', '),
      }))
      return { period, days }
    })
    .filter((g) => g.days.length)
})
</script>

<style scoped>
.camp-panel {
  background: var(--card-bg);
  border: 1px solid var(--card-border);
  border-radius: 10px;
  box-shadow: var(--card-shadow);
  padding: 16px 20px 24px;
  max-width: 1100px;
  margin: 0 auto;
}
.list-filters {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 12px;
}
.list-filters select {
  padding: 6px 10px;
  border: 1px solid var(--input-border);
  border-radius: 8px;
  background: var(--input-bg);
  color: var(--input-color);
}
.btn-toggle--active {
  border-color: var(--accent);
  color: var(--accent);
  background: var(--accent-bg);
}
.list-badge {
  display: inline-block;
  min-width: 20px;
  border-radius: 999px;
  background: var(--bg-hover);
  font-size: 0.75rem;
  text-align: center;
  margin-left: 4px;
}
.list-period {
  font-size: 1rem;
  font-weight: 700;
  margin: 16px 0 6px;
}
.list-day-head {
  display: flex;
  justify-content: space-between;
  gap: 8px;
  padding: 6px 10px;
  background: var(--bg-elevated);
  border-top: 1px solid var(--border);
  border-bottom: 1px solid var(--border);
  font-size: 0.88rem;
  color: var(--text-secondary);
}
.list-day-resp {
  color: var(--text-muted);
}
.list-row {
  display: grid;
  grid-template-columns: 40px 44px 70px 1fr minmax(0, 180px);
  gap: 10px;
  align-items: start;
  padding: 8px 10px;
  border-bottom: 1px solid var(--border);
  color: inherit;
  text-decoration: none;
}
.list-row:hover {
  background: var(--bg-hover);
}
.list-no {
  font-weight: 700;
  font-size: 0.82rem;
  padding-top: 2px;
}
.list-cat {
  border-radius: 999px;
  font-size: 0.75rem;
  font-weight: 700;
  text-align: center;
  padding: 2px 0;
}
.list-time {
  display: flex;
  flex-direction: column;
  font-weight: 600;
}
.list-time small,
.list-loc {
  color: var(--text-muted);
  font-weight: 400;
  font-size: 0.8rem;
}
.list-title {
  display: flex;
  flex-wrap: wrap;
  align-items: baseline;
  gap: 4px 8px;
  font-weight: 600;
}
.list-loc {
  flex-basis: 100%;
}
.list-label {
  font-size: 0.72rem;
  color: var(--text-muted);
  font-weight: 500;
}
.list-resp {
  font-size: 0.82rem;
  color: var(--text-secondary);
  text-align: right;
}
@media (max-width: 640px) {
  .list-row {
    grid-template-columns: 36px 40px 60px 1fr;
  }
  .list-resp {
    grid-column: 4;
    text-align: left;
  }
}
</style>
