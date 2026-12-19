import { describe, expect, it } from 'vitest'
import { mount, flushPromises } from '@vue/test-utils'
import { createMemoryHistory, createRouter } from 'vue-router'
import AppSwitcher from './AppSwitcher.vue'

async function setup(path: string, switchable = true) {
  const router = createRouter({
    history: createMemoryHistory(),
    routes: [
      { path: '/', component: { template: '<div />' } },
      { path: '/camp', component: { template: '<div />' } },
      { path: '/camp/:id', component: { template: '<div />' } },
    ],
  })
  await router.push(path)
  await router.isReady()
  const wrapper = mount(AppSwitcher, { props: { switchable }, global: { plugins: [router] }, attachTo: document.body })
  return { wrapper, router }
}

describe('AppSwitcher', () => {
  it('shows DPWeb with an arrow that leads to Lager', async () => {
    const { wrapper, router } = await setup('/')
    expect(wrapper.find('.app-switcher-title').text()).toBe('DPWeb')
    await wrapper.find('.app-switcher-toggle').trigger('click')
    await wrapper.find('[data-testid="app-switcher-camp"]').trigger('click')
    await flushPromises()
    expect(router.currentRoute.value.path).toBe('/camp')
    expect(wrapper.find('.app-switcher-title').text()).toBe('Lager')
    wrapper.unmount()
  })

  it('titles camp pages Lager and switches back to DPWeb', async () => {
    const { wrapper, router } = await setup('/camp/abc')
    expect(wrapper.find('.app-switcher-title').text()).toBe('Lager')
    await wrapper.find('.app-switcher-toggle').trigger('click')
    await wrapper.find('[data-testid="app-switcher-dpw"]').trigger('click')
    await flushPromises()
    expect(router.currentRoute.value.path).toBe('/')
    expect(wrapper.find('.app-switcher-title').text()).toBe('DPWeb')
    wrapper.unmount()
  })

  it('has no arrow when the camp planning is switched off', async () => {
    const { wrapper } = await setup('/', false)
    expect(wrapper.find('.app-switcher-title').text()).toBe('DPWeb')
    expect(wrapper.find('.app-switcher-toggle').exists()).toBe(false)
    expect(wrapper.attributes('data-tour')).toBeUndefined()
    wrapper.unmount()
  })
})
