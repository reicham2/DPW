import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import { flushPromises, mount, type VueWrapper } from '@vue/test-utils'
import FeatureTogglesPanel from './FeatureTogglesPanel.vue'
import { applyFeatureFlags, applyRuntimeConfig, config, FEATURE_IDS } from '../config'

const { apiFetchMock } = vi.hoisted(() => ({ apiFetchMock: vi.fn() }))
vi.mock('../composables/useApi', () => ({
  apiFetch: apiFetchMock,
  formatApiError: (e: unknown) => String(e instanceof Error ? e.message : e),
}))

function allOn() {
  return Object.fromEntries(FEATURE_IDS.map((id) => [id, true]))
}

describe('FeatureTogglesPanel', () => {
  let wrapper: VueWrapper | undefined
  beforeEach(() => {
    apiFetchMock.mockReset()
    applyFeatureFlags(allOn())
  })
  afterEach(() => {
    wrapper?.unmount()
    wrapper = undefined
  })

  it('saves only the changed switches and applies the server answer', async () => {
    apiFetchMock.mockResolvedValue({ ok: true, json: async () => ({ ...allOn(), mail: false }) })
    wrapper = mount(FeatureTogglesPanel)
    const save = wrapper.findAll('button').find((b) => b.text() === 'Speichern')!
    expect(save.attributes('disabled')).toBeDefined()

    await wrapper.find('[data-testid="feature-mail"]').setValue('off')
    expect(save.attributes('disabled')).toBeUndefined()
    await save.trigger('click')
    await flushPromises()

    expect(apiFetchMock).toHaveBeenCalledWith('/api/admin/features', {
      method: 'PUT',
      body: JSON.stringify({ mail: false }),
    })
    expect(config.FEATURES.mail).toBe(false)
    expect(wrapper.text()).toContain('Gespeichert.')
  })

  it('keeps the draft and shows the error when saving fails', async () => {
    apiFetchMock.mockResolvedValue({ ok: false, text: async () => 'Keine Berechtigung' })
    wrapper = mount(FeatureTogglesPanel)
    await wrapper.find('[data-testid="feature-forms"]').setValue('off')
    await wrapper.findAll('button').find((b) => b.text() === 'Speichern')!.trigger('click')
    await flushPromises()

    expect(config.FEATURES.forms).toBe(true)
    expect(wrapper.text()).toContain('Keine Berechtigung')
    expect((wrapper.find('[data-testid="feature-forms"]').element as HTMLSelectElement).value).toBe('off')
  })

  it('releases a feature for admins only', async () => {
    apiFetchMock.mockResolvedValue({ ok: true, json: async () => ({ ...allOn(), camp: 'admin' }) })
    wrapper = mount(FeatureTogglesPanel)
    const notificationOptions = wrapper.find('[data-testid="feature-notification_mail"]').findAll('option').map((o) => o.text())
    expect(notificationOptions).toEqual(['Für alle', 'Aus'])
    await wrapper.find('[data-testid="feature-camp"]').setValue('admin')
    await wrapper.findAll('button').find((b) => b.text() === 'Speichern')!.trigger('click')
    await flushPromises()
    expect(apiFetchMock).toHaveBeenCalledWith('/api/admin/features', { method: 'PUT', body: JSON.stringify({ camp: 'admin' }) })
    expect(config.FEATURES.camp).toBe('admin')
  })

  it('discards local changes', async () => {
    wrapper = mount(FeatureTogglesPanel)
    await wrapper.find('[data-testid="feature-idea_box"]').setValue('off')
    await wrapper.findAll('button').find((b) => b.text() === 'Änderungen verwerfen')!.trigger('click')
    expect((wrapper.find('[data-testid="feature-idea_box"]').element as HTMLSelectElement).value).toBe('all')
    expect(apiFetchMock).not.toHaveBeenCalled()
  })
})

describe('feature flags in the runtime config', () => {
  it('shows admin-only features to system administrators only', async () => {
    const { isFeatureEnabled } = await import('../composables/useFeatures')
    applyFeatureFlags({ camp: 'admin' })
    config.FEATURE_ADMIN = false
    expect(isFeatureEnabled('camp')).toBe(false)
    config.FEATURE_ADMIN = true
    expect(isFeatureEnabled('camp')).toBe(true)
    config.FEATURE_ADMIN = false
    applyFeatureFlags(allOn())
  })

  it('hides WordPress publishing while the feature is off, even when configured', () => {
    applyFeatureFlags(allOn())
    applyRuntimeConfig({ wpPublishingEnabled: true })
    expect(config.WP_PUBLISHING_ENABLED).toBe(true)
    applyFeatureFlags({ event_publication: false, unknown: false, mail: 'no' })
    expect(config.WP_PUBLISHING_ENABLED).toBe(false)
    expect(config.FEATURES.mail).toBe(true)
    applyRuntimeConfig({ features: { event_publication: true } })
    expect(config.WP_PUBLISHING_ENABLED).toBe(true)
  })
})
