<template>
  <section class="camp-panel">
    <div class="camp-panel-head">
      <h2>Material</h2>
      <label class="form-check mat-open">
        <input v-model="onlyOpen" type="checkbox" />
        <span>Nur offenes Material</span>
      </label>
    </div>
    <p class="camp-panel-desc">Alles Material des Lagers nach Listen (z. B. Einkauf, Packliste). Material eines Blocks erfasst du im Block selbst.</p>
    <p v-if="!camp?.material_lists.length" class="empty">Noch keine Materialliste. Lege sie in den Einstellungen an.</p>
    <div v-for="list in camp?.material_lists ?? []" :key="list.id" class="mat-group">
      <h3 class="form-section-title">{{ list.name }} <span class="mat-count">{{ countLabel(list.id) }}</span></h3>
      <CampMaterialTable :items="itemsOf(list.id)" :list-id="list.id" :activity-id="null" show-activity />
    </div>
  </section>
</template>

<script setup lang="ts">
import { ref } from 'vue'
import CampMaterialTable from './CampMaterialTable.vue'
import { useCamps } from '../../composables/useCamps'

const { current: camp } = useCamps()
const onlyOpen = ref(false)

function itemsOf(listId: string) {
  return (camp.value?.material_items ?? []).filter((i) => i.list_id === listId && (!onlyOpen.value || !i.done))
}
function countLabel(listId: string) {
  const all = (camp.value?.material_items ?? []).filter((i) => i.list_id === listId)
  const done = all.filter((i) => i.done).length
  return all.length ? `${done}/${all.length} erledigt` : 'leer'
}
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
.camp-panel-head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-wrap: wrap;
}
.camp-panel-head h2 {
  font-size: 1.1rem;
  font-weight: 700;
}
.camp-panel-desc {
  color: var(--text-muted);
  font-size: 0.88rem;
  margin: 4px 0 12px;
}
.mat-group {
  margin-top: 16px;
}
.mat-count {
  font-weight: 400;
  color: var(--text-muted);
  font-size: 0.82rem;
  margin-left: 6px;
}
</style>
