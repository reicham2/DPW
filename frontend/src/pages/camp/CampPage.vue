<template>
  <p v-if="currentLoading && !camp" class="empty">Lädt…</p>
  <div v-else-if="currentMissing" class="empty">
    Dieses Lager gibt es nicht (mehr) oder du hast keinen Zugriff.
    <router-link to="/camp">Zu meinen Lagern</router-link>
  </div>
  <template v-else-if="camp">
    <header class="camp-header">
      <router-link to="/camp" class="btn-back" aria-label="Zu meinen Lagern" title="Zu meinen Lagern">
        <ArrowLeft :size="16" aria-hidden="true" />
      </router-link>
      <div class="camp-header-text">
        <h1>{{ camp.camp.title }}</h1>
        <div class="camp-header-meta">
          <span v-if="camp.camp.motto">{{ camp.camp.motto }}</span>
          <span v-if="dateRange">{{ dateRange }}</span>
          <DepartmentBadge v-if="camp.camp.department" :department="camp.camp.department" />
          <span v-if="camp.my_role === 'guest'" class="camp-readonly"><Eye :size="13" aria-hidden="true" /> Nur lesen</span>
        </div>
      </div>
    </header>

    <nav class="tab-bar camp-tabs" data-tour="camp-tabs">
      <router-link v-for="t in tabs" :key="t.key" :to="`/camp/${campId}/${t.key}`" class="tab-btn" :class="{ 'tab-btn--active': activeTab === t.key }">
        <component :is="t.icon" :size="16" aria-hidden="true" />
        {{ t.label }}
      </router-link>
    </nav>

    <div class="camp-tab-content">
      <CampActivityDetail v-if="activityId" :key="activityId" :activity-id="activityId" />
      <CampPicasso v-else-if="activeTab === 'program'" />
      <CampActivityList v-else-if="activeTab === 'activities'" />
      <CampMaterial v-else-if="activeTab === 'material'" />
      <CampLagerdraht v-else-if="activeTab === 'lagerdraht'" />
      <CampAdmin v-else-if="activeTab === 'admin'" />
    </div>
  </template>
  <ErrorAlert :error="error" />
</template>

<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { useRoute } from 'vue-router'
import { ArrowLeft, BookImage, CalendarRange, Eye, ListChecks, Package, Settings } from 'lucide-vue-next'
import ErrorAlert from '../../components/ErrorAlert.vue'
import DepartmentBadge from '../../components/DepartmentBadge.vue'
import CampPicasso from '../../components/camp/CampPicasso.vue'
import CampActivityList from '../../components/camp/CampActivityList.vue'
import CampLagerdraht from '../../components/camp/CampLagerdraht.vue'
import CampActivityDetail from '../../components/camp/CampActivityDetail.vue'
import CampMaterial from '../../components/camp/CampMaterial.vue'
import CampAdmin from '../../components/camp/CampAdmin.vue'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { formatApiError } from '../../composables/useApi'
import { formatDateRange } from '../../utils/campProgram'

const route = useRoute()
const { current: camp, currentLoading, currentMissing, loadCamp } = useCamps()
const { periods } = useCampLookups()
const error = ref<string | null>(null)

const campId = computed(() => String(route.params.campId ?? ''))
const activityId = computed(() => (route.params.activityId ? String(route.params.activityId) : ''))
const activeTab = computed(() => (activityId.value ? 'program' : String(route.params.tab || 'program')))
const dateRange = computed(() => {
  const p = periods.value
  return p.length ? formatDateRange(p[0].start_date, p.reduce((m, x) => (x.end_date > m ? x.end_date : m), p[0].end_date)) : ''
})

const tabs = [
  { key: 'program', label: 'Programm', icon: CalendarRange },
  { key: 'activities', label: 'Blöcke', icon: ListChecks },
  { key: 'material', label: 'Material', icon: Package },
  { key: 'lagerdraht', label: 'Lagerdraht', icon: BookImage },
  { key: 'admin', label: 'Einstellungen', icon: Settings },
]

watch(campId, async (id) => {
  if (!id) return
  try {
    error.value = null
    await loadCamp(id)
  } catch (e) {
    error.value = formatApiError(e)
  }
}, { immediate: true })
</script>

<style scoped>
.camp-header {
  display: flex;
  align-items: center;
  gap: 12px;
  padding: 20px 0 8px;
}
.camp-header-text {
  min-width: 0;
}
.camp-header h1 {
  font-size: 1.5rem;
  font-weight: 700;
}
.camp-header-meta {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
  color: var(--text-muted);
  font-size: 0.88rem;
}
.camp-readonly {
  display: inline-flex;
  align-items: center;
  gap: 4px;
}
.camp-tabs {
  display: flex;
  gap: 4px;
  border-bottom: 1px solid var(--border);
  margin-bottom: 16px;
  overflow-x: auto;
  scrollbar-width: none;
}
.tab-btn {
  display: flex;
  align-items: center;
  gap: 6px;
  padding: 10px 16px;
  font-size: 0.88rem;
  font-weight: 600;
  color: var(--text-muted);
  border-bottom: 2px solid transparent;
  margin-bottom: -1px;
  text-decoration: none;
  white-space: nowrap;
}
.tab-btn:hover {
  color: var(--text-secondary);
}
.tab-btn--active {
  color: var(--accent);
  border-bottom-color: var(--accent);
}
</style>
