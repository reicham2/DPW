import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import { flushPromises, mount, type VueWrapper } from '@vue/test-utils'
import ActivityImportManager from './ActivityImportManager.vue'
import { buildDatenlisteWorkbook } from '../utils/activityImportFixture'

const { apiFetchMock } = vi.hoisted(() => ({ apiFetchMock: vi.fn() }))
vi.mock('../composables/useApi', () => ({ apiFetch: apiFetchMock }))

const config = {
  legend: ['PI', 'P', 'W', 'B', 'PL', 'WL', 'L', 'StL', 'AL', 'ER', 'E', 'Präs', 'APV', 'PIL', 'BL'].map(code => ({ code, label: '' })),
  types: [
    { name: 'Schnuppertag', pattern: 'Schnupper', start_time: '13:00', end_time: '16:00', enabled: true },
    { name: 'Plauschabig', pattern: 'Plauschabend', start_time: '18:00', end_time: '21:00', enabled: true },
    { name: 'Aktivität', pattern: 'Aktivität', start_time: '13:00', end_time: '16:00', enabled: true },
  ],
  departments: [
    { department: 'Pfadi', codes: ['PI', 'P'] },
    { department: 'Wölfe', codes: ['W'] },
    { department: 'Biber', codes: ['B'] },
  ],
}

const batch = {
  id: '11111111-1111-1111-1111-111111111111', file_name: '2027_Daten.xlsm', created_by_name: 'Admin',
  activity_count: 42, remaining_count: 42, modified_count: 3, created_at: '2026-12-03T10:00:00Z',
  undo_until: '2026-12-17T10:00:00Z', can_undo: true, undone_at: null, undone_by_name: null, undone_count: null,
  publish_events: true, publication_count: 42, published_count: 40, website_sync_running: false,
  website_sync_finished_at: '2026-12-03T10:01:00Z', pending_website_deletions: 0,
}

function ok(body: unknown) {
  return { ok: true, status: 200, json: async () => body, text: async () => JSON.stringify(body) }
}

let duplicateFirst = false
let wpConfigured = true

function route(url: string, init?: RequestInit) {
  const method = init?.method ?? 'GET'
  if (url === '/api/departments') return ok(['Allgemein', 'Biber', 'Pfadi', 'Wölfe'].map(name => ({ name, color: '#000' })))
  if (url === '/api/admin/activity-import/config' && method === 'GET')
    return ok({ ...config, wp_configured: wpConfigured, default_event_template_departments: ['Pfadi', 'Wölfe'] })
  if (url === '/api/admin/activity-import/config' && method === 'PUT') return ok(JSON.parse(String(init!.body)))
  if (url === '/api/admin/activity-import/batches') return ok({ batches: [batch], undo_days: 14 })
  if (url === '/api/admin/activity-import/preview') {
    const items = JSON.parse(String(init!.body)).items as object[]
    return ok({ items: items.map((item, i) => ({ ...item, duplicate: duplicateFirst && i === 0 })) })
  }
  if (url === '/api/admin/activity-import') {
    const items = JSON.parse(String(init!.body)).items as object[]
    const publish = JSON.parse(String(init!.body)).publish_events === true
    return ok({ batch_id: batch.id, created_count: items.length, skipped_count: 0, undo_days: 14, publish_events: publish })
  }
  if (url === `/api/admin/activity-import/batches/${batch.id}/undo`) return ok({ deleted_count: 42, website_events_to_remove: 40 })
  if (url === `/api/admin/activity-import/batches/${batch.id}/website-sync`) return ok({ started: true })
  throw new Error(`unexpected ${method} ${url}`)
}

async function upload(wrapper: VueWrapper) {
  const input = wrapper.get('[data-testid="import-file"]')
  const file = new File([buildDatenlisteWorkbook() as BlobPart], '2027_Daten.xlsm')
  Object.defineProperty(input.element, 'files', { value: [file], configurable: true })
  await input.trigger('change')
  for (let i = 0; i < 5; i++) await flushPromises()
}

function calls(url: string) {
  return apiFetchMock.mock.calls.filter(([u]) => u === url)
}

describe('ActivityImportManager', () => {
  let wrapper: VueWrapper | undefined
  beforeEach(() => {
    duplicateFirst = false
    wpConfigured = true
    apiFetchMock.mockReset()
    apiFetchMock.mockImplementation(async (url: string, init?: RequestInit) => route(url, init))
  })
  afterEach(() => {
    wrapper?.unmount()
    wrapper = undefined
  })

  it('shows the per-Stufe preview table and imports exactly the selected activities', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await upload(wrapper)

    const table = wrapper.get('[data-testid="import-plan"]')
    expect(table.findAll('tbody tr')).toHaveLength(17)
    expect(table.text()).toContain('Sa 11.09.2027')
    expect(table.text()).toContain('PKZ Schnupperaktivität')
    expect(wrapper.get('[data-testid="import-summary"]').text()).toContain('42 Aktivitäten werden erstellt')
    expect(table.get('tfoot').text()).toMatch(/Total\s*10\s*17\s*15/)

    // Untick the Biber activity on 23.01.
    const firstRowBoxes = table.findAll('tbody tr')[0].findAll('input[type="checkbox"]')
    expect(firstRowBoxes).toHaveLength(3)
    await firstRowBoxes[0].setValue(false)
    expect(wrapper.get('[data-testid="import-summary"]').text()).toContain('41 Aktivitäten werden erstellt')

    await wrapper.get('[data-testid="import-confirm"]').trigger('click')
    await flushPromises()
    const [, init] = calls('/api/admin/activity-import')[0]
    const body = JSON.parse(String(init.body))
    expect(body.file_name).toBe('2027_Daten.xlsm')
    expect(body.publish_events).toBe(false)
    expect(body.items).toHaveLength(41)
    expect(body.items[0]).toEqual({ title: 'Aktivität', date: '2027-01-23', start_time: '13:00', end_time: '16:00', department: 'Pfadi' })
    expect(wrapper.text()).toContain('41 Aktivitäten wurden erstellt')
  })

  it('lets the admin add a Stufe that is not named in Wer?', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await upload(wrapper)
    // Columns follow /api/departments order: Biber, Pfadi, Wölfe. The 07.10 Plauschabend has only PL, PI, P.
    const row = wrapper.get('[data-testid="import-plan"]').findAll('tbody tr').find(r => r.text().includes('07.10.2027'))!
    const boxes = row.findAll('input[type="checkbox"]')
    expect(boxes.map(b => (b.element as HTMLInputElement).checked)).toEqual([false, true, false])
    expect(boxes[2].classes()).toContain('manual-pick')
    await boxes[2].setValue(true)
    expect(wrapper.get('[data-testid="import-summary"]').text()).toContain('43 Aktivitäten werden erstellt')
    await wrapper.get('[data-testid="import-confirm"]').trigger('click')
    await flushPromises()
    const body = JSON.parse(String(calls('/api/admin/activity-import')[0][1].body))
    expect(body.items).toContainEqual({ title: 'Plauschabend Wölfe / Pfadi', date: '2027-10-07', start_time: '18:00', end_time: '21:00', department: 'Wölfe' })
  })

  it('marks activities that already exist and leaves them out', async () => {
    duplicateFirst = true
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await upload(wrapper)
    expect(wrapper.get('[data-testid="import-plan"]').text()).toContain('vorhanden')
    expect(wrapper.get('[data-testid="import-summary"]').text()).toContain('41 Aktivitäten werden erstellt')
  })

  it('undoes an import after confirmation', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await wrapper.findAll('.subnav-btn')[1].trigger('click')
    await flushPromises()
    expect(wrapper.text()).toContain('Rückgängig möglich bis')
    await wrapper.get('.btn-danger').trigger('click')
    expect(wrapper.text()).toContain('endgültig gelöscht')
    expect(wrapper.text()).toContain('3 davon wurden seit dem Import bearbeitet')
    expect(wrapper.text()).toContain('Die 40 veröffentlichten Events werden auch von der Website entfernt')
    await wrapper.get('[data-testid="undo-confirm"]').trigger('click')
    await flushPromises()
    expect(calls(`/api/admin/activity-import/batches/${batch.id}/undo`)).toHaveLength(1)
    expect(wrapper.text()).toContain('42 importierte Aktivitäten wurden gelöscht')
    expect(wrapper.text()).toContain('40 Events werden im Hintergrund von der Website entfernt')
  })

  it('saves department codes, types and legend from the settings', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await wrapper.findAll('.subnav-btn')[2].trigger('click')
    const allgemein = wrapper.findAll('.dept-mapping-row').find(row => row.text().includes('Allgemein'))!
    await allgemein.findAll('.code-chip').find(chip => chip.text() === 'L')!.trigger('click')
    await wrapper.findAll('button').find(b => b.text() === 'Einstellungen speichern')!.trigger('click')
    await flushPromises()
    const [, init] = calls('/api/admin/activity-import/config').find(([, i]) => i?.method === 'PUT')!
    const saved = JSON.parse(String(init.body))
    expect(saved.departments).toContainEqual({ department: 'Allgemein', codes: ['L'], types: null })
    expect(saved.types.map((t: { name: string }) => t.name)).toEqual(['Schnuppertag', 'Plauschabig', 'Aktivität'])
    expect(wrapper.text()).toContain('Einstellungen gespeichert')
  })

  it('lists the types as collapsible sections: defaults and one per Stufe', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await wrapper.findAll('.subnav-btn')[2].trigger('click')
    const toggles = wrapper.findAll('.type-list__toggle')
    expect(toggles.map(t => t.text())).toEqual([
      'Standard für alle Stufen3 Typen',
      expect.stringContaining('Standardtypen'),
      expect.stringContaining('Standardtypen'),
      expect.stringContaining('Standardtypen'),
      expect.stringContaining('Standardtypen'),
    ])
    // Everything starts collapsed.
    expect(toggles.every(t => t.attributes('aria-expanded') === 'false')).toBe(true)
    expect(wrapper.findAll('[data-testid="types-table"]')).toHaveLength(0)

    await toggles[0].trigger('click')
    expect(toggles[0].attributes('aria-expanded')).toBe('true')
    expect(wrapper.findAll('[data-testid="types-table"] tbody tr')).toHaveLength(3)
    await toggles[0].trigger('click')
    expect(wrapper.findAll('[data-testid="types-table"]')).toHaveLength(0)
  })

  it('gives a Stufe its own types, starting from the defaults', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await wrapper.findAll('.subnav-btn')[2].trigger('click')
    const biber = () => wrapper!.get('[data-testid="type-list-Biber"]')
    await biber().get('.type-list__toggle').trigger('click')
    expect(biber().text()).toContain('Biber verwendet die Standardtypen')
    await biber().get('[data-testid="own-types"]').setValue(true)
    expect(biber().get('.type-list__meta').text()).toBe('3 eigene Typen')
    const rows = biber().findAll('[data-testid="types-table"] tbody tr')
    expect(rows).toHaveLength(3)
    await rows[2].findAll('input')[2].setValue('09:30')
    await rows[0].get('.btn-delete').trigger('click')
    expect(biber().get('.type-list__meta').text()).toBe('2 eigene Typen')

    // The defaults stay unchanged and can be open at the same time.
    const standard = wrapper.get('[data-testid="type-list-standard"]')
    await standard.get('.type-list__toggle').trigger('click')
    expect(standard.findAll('[data-testid="types-table"] tbody tr')[2].findAll('input')[2].element).toHaveProperty('value', '13:00')
    expect(biber().findAll('[data-testid="types-table"] tbody tr')).toHaveLength(2)

    await wrapper.findAll('button').find(b => b.text() === 'Einstellungen speichern')!.trigger('click')
    await flushPromises()
    const [, init] = calls('/api/admin/activity-import/config').find(([, i]) => i?.method === 'PUT')!
    const saved = JSON.parse(String(init.body))
    const biberSaved = saved.departments.find((m: { department: string }) => m.department === 'Biber')
    expect(biberSaved.codes).toEqual(['B'])
    expect(biberSaved.types.map((t: { name: string; start_time: string }) => `${t.name} ${t.start_time}`))
      .toEqual(['Plauschabig 18:00', 'Aktivität 09:30'])
    expect(saved.types).toHaveLength(3)
    expect(saved.departments.find((m: { department: string }) => m.department === 'Pfadi').types).toBeNull()
  })

  it('returns a Stufe to the default types', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await wrapper.findAll('.subnav-btn')[2].trigger('click')
    const pfadi = () => wrapper!.get('[data-testid="type-list-Pfadi"]')
    await pfadi().get('.type-list__toggle').trigger('click')
    await pfadi().get('[data-testid="own-types"]').setValue(true)
    await pfadi().get('[data-testid="own-types"]').setValue(false)
    expect(pfadi().get('.type-list__meta').text()).toBe('Standardtypen')
    expect(pfadi().find('[data-testid="types-table"]').exists()).toBe(false)
  })

  it('publishes imported activities as Events when chosen and warns about Stufen without default template', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await upload(wrapper)
    const publish = wrapper.get('[data-testid="import-publish"]')
    expect((publish.element as HTMLInputElement).disabled).toBe(false)
    await publish.setValue(true)
    expect(wrapper.text()).toContain('Ohne Standard-Eventvorlage: Biber')
    expect(wrapper.get('[data-testid="import-confirm"]').text()).toContain('importieren und veröffentlichen')
    await wrapper.get('[data-testid="import-confirm"]').trigger('click')
    await flushPromises()
    const [, init] = calls('/api/admin/activity-import')[0]
    expect(JSON.parse(String(init.body)).publish_events).toBe(true)
    expect(wrapper.text()).toContain('im Hintergrund auf der Website veröffentlicht')
  })

  it('cannot publish without a WordPress connection', async () => {
    wpConfigured = false
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await upload(wrapper)
    expect((wrapper.get('[data-testid="import-publish"]').element as HTMLInputElement).disabled).toBe(true)
    expect(wrapper.text()).toContain('WordPress-Anbindung')
  })

  it('shows the website status and retries missing Events', async () => {
    wrapper = mount(ActivityImportManager)
    await flushPromises()
    await wrapper.findAll('.subnav-btn')[1].trigger('click')
    await flushPromises()
    expect(wrapper.get('[data-testid="batch-website"]').text()).toContain('40 von 42 Events veröffentlicht')
    await wrapper.findAll('button').find(b => b.text() === 'Erneut versuchen')!.trigger('click')
    await flushPromises()
    expect(calls(`/api/admin/activity-import/batches/${batch.id}/website-sync`)).toHaveLength(1)
  })
})
