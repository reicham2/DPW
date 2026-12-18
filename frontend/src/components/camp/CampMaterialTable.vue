<template>
  <div class="table-scroll">
    <table class="mat-table">
      <thead>
        <tr>
          <th class="mat-col-done"><span class="sr-only">Erledigt</span></th>
          <th class="mat-col-qty">Menge</th>
          <th class="mat-col-unit">Einheit</th>
          <th>Artikel</th>
          <th class="mat-col-list">Liste</th>
          <th v-if="showActivity">Block</th>
          <th v-if="canEdit" class="mat-col-del" />
        </tr>
      </thead>
      <tbody>
        <tr v-for="item in items" :key="item.id" :class="{ 'mat-done': item.done }">
          <td><input type="checkbox" :checked="item.done" aria-label="Erledigt" :disabled="!canEdit" @change="save(item.id, { done: ($event.target as HTMLInputElement).checked })" /></td>
          <td><input type="number" min="0" step="any" :value="item.quantity ?? ''" aria-label="Menge" :disabled="!canEdit" @change="save(item.id, { quantity: num(($event.target as HTMLInputElement).value) })" /></td>
          <td><input :value="item.unit" maxlength="30" aria-label="Einheit" :disabled="!canEdit" @change="save(item.id, { unit: ($event.target as HTMLInputElement).value })" /></td>
          <td><input :value="item.article" maxlength="200" aria-label="Artikel" :disabled="!canEdit" @change="save(item.id, { article: ($event.target as HTMLInputElement).value })" /></td>
          <td>
            <select :value="item.list_id" aria-label="Materialliste" :disabled="!canEdit" @change="save(item.id, { list_id: ($event.target as HTMLSelectElement).value })">
              <option v-for="l in camp?.material_lists ?? []" :key="l.id" :value="l.id">{{ l.name }}</option>
            </select>
          </td>
          <td v-if="showActivity" class="mat-activity">
            <router-link v-if="item.activity_id && activityById.get(item.activity_id)" :to="`/camp/${camp?.camp.id}/activity/${item.activity_id}`">{{ activityById.get(item.activity_id)!.title }}</router-link>
            <span v-else class="mat-muted">Lager</span>
          </td>
          <td v-if="canEdit">
            <button type="button" class="btn-remove-sm" aria-label="Material entfernen" title="Material entfernen" @click="remove(item.id)"><X :size="14" aria-hidden="true" /></button>
          </td>
        </tr>
        <tr v-if="canEdit" class="mat-new">
          <td />
          <td><input v-model="draft.quantity" type="number" min="0" step="any" aria-label="Neue Menge" placeholder="Menge" /></td>
          <td><input v-model="draft.unit" maxlength="30" aria-label="Neue Einheit" placeholder="Einheit" /></td>
          <td><input v-model="draft.article" maxlength="200" aria-label="Neuer Artikel" placeholder="Artikel" @keydown.enter.prevent="add" /></td>
          <td>
            <select v-model="draft.list_id" aria-label="Liste für neues Material">
              <option v-for="l in camp?.material_lists ?? []" :key="l.id" :value="l.id">{{ l.name }}</option>
            </select>
          </td>
          <td v-if="showActivity" />
          <td><button type="button" class="btn-add mat-add" :disabled="!draft.article.trim() || !draft.list_id || busy" aria-label="Material hinzufügen" title="Material hinzufügen" @click="add"><Plus :size="14" aria-hidden="true" /></button></td>
        </tr>
        <tr v-if="!items.length && !canEdit"><td :colspan="6" class="mat-muted">Kein Material erfasst.</td></tr>
      </tbody>
    </table>
  </div>
  <ErrorAlert :error="error" />
</template>

<script setup lang="ts">
import { reactive, ref, watch } from 'vue'
import { Plus, X } from 'lucide-vue-next'
import ErrorAlert from '../ErrorAlert.vue'
import type { CampMaterialItem } from '../../types'
import { useCamps, useCampLookups } from '../../composables/useCamps'
import { formatApiError } from '../../composables/useApi'

const props = defineProps<{ items: CampMaterialItem[]; activityId?: string | null; listId?: string; showActivity?: boolean }>()
const { current: camp, createResource, updateResource, deleteResource } = useCamps()
const { canEdit, activityById } = useCampLookups()

const error = ref<string | null>(null)
const busy = ref(false)
const draft = reactive({ quantity: '' as string | number, unit: '', article: '', list_id: '' })

watch(() => [props.listId, camp.value?.material_lists], () => {
  if (!draft.list_id || !camp.value?.material_lists.some((l) => l.id === draft.list_id))
    draft.list_id = props.listId ?? camp.value?.material_lists[0]?.id ?? ''
}, { immediate: true })

function num(v: string): number | null {
  if (v === '') return null
  const n = Number(v)
  return Number.isFinite(n) ? n : null
}

async function save(id: string, patch: Record<string, unknown>) {
  try {
    await updateResource('material-items', id, patch)
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  }
}

async function remove(id: string) {
  try {
    await deleteResource('material-items', id)
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  }
}

async function add() {
  if (!draft.article.trim() || !draft.list_id) return
  busy.value = true
  try {
    await createResource('material-items', {
      list_id: draft.list_id,
      activity_id: props.activityId ?? null,
      article: draft.article,
      unit: draft.unit,
      quantity: num(String(draft.quantity)),
    })
    draft.article = ''
    draft.unit = ''
    draft.quantity = ''
    error.value = null
  } catch (e) {
    error.value = formatApiError(e)
  } finally {
    busy.value = false
  }
}
</script>

<style scoped>
.table-scroll {
  overflow-x: auto;
}
.mat-table {
  width: 100%;
  border-collapse: collapse;
  min-width: 560px;
}
.mat-table th {
  text-align: left;
  font-size: 0.8rem;
  color: var(--text-muted);
  padding: 4px;
}
.mat-table td {
  padding: 3px 4px;
}
.mat-table input:not([type='checkbox']),
.mat-table select {
  width: 100%;
  padding: 6px 8px;
  border: 1px solid var(--input-border);
  border-radius: 7px;
  background: var(--input-bg);
  color: var(--input-color);
  font: inherit;
  font-size: 0.88rem;
}
.mat-col-done { width: 32px; }
.mat-col-qty { width: 80px; }
.mat-col-unit { width: 90px; }
.mat-col-list { width: 150px; }
.mat-col-del { width: 36px; }
.mat-done input:not([type='checkbox']) {
  text-decoration: line-through;
  color: var(--text-muted);
}
.mat-activity a {
  color: var(--accent);
  font-size: 0.88rem;
}
.mat-muted {
  color: var(--text-muted);
  font-size: 0.85rem;
}
.mat-add {
  padding: 6px 8px;
}
.sr-only {
  position: absolute;
  width: 1px;
  height: 1px;
  overflow: hidden;
  clip: rect(0 0 0 0);
}
</style>
