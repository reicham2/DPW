<template>
  <div>
    <!-- Public routes (e.g. /forms/:id) render without nav and without auth -->
    <template v-if="isPublicRoute || isSetupRoute">
      <div v-if="route.path === '/guest-edit'" class="app">
        <router-view />
      </div>
      <router-view v-else />
    </template>
    <template v-else>
    <nav class="global-nav">
      <div class="global-nav-inner" :class="{ 'global-nav-inner--wide': isWideLayout }">
        <button
          v-if="user"
          class="global-nav-burger"
          data-tour="nav-burger"
          :class="{ 'global-nav-burger--open': mobileMenuOpen }"
          @click="mobileMenuOpen = !mobileMenuOpen"
          :aria-label="mobileMenuOpen ? 'Menü schliessen' : 'Menü öffnen'"
          :aria-expanded="mobileMenuOpen"
        >
          <span class="burger-line" />
          <span class="burger-line" />
          <span class="burger-line" />
        </button>
        <router-link :to="inCamp ? '/camp' : '/'" class="global-nav-logo">
          <img src="/logo.png" alt="DPWeb" class="global-nav-logo-img" />
        </router-link>
        <AppSwitcher :switchable="!!user && isFeatureEnabled('camp')" />
        <div v-if="user && inCamp" class="global-nav-links">
          <router-link to="/camp" class="global-nav-link" :class="{ 'global-nav-link--active': route.path === '/camp' }">Meine Lager</router-link>
        </div>
        <div v-else-if="user" class="global-nav-links" data-tour="nav-links">
          <router-link to="/" class="global-nav-link" :class="{ 'global-nav-link--active': route.path === '/' || route.path.startsWith('/activities') }">Aktivitäten</router-link>
          <router-link to="/stats" class="global-nav-link" data-tour="nav-stats" :class="{ 'global-nav-link--active': route.path === '/stats' }">Statistik</router-link>
          <router-link v-if="showIdeenkiste" to="/ideas" class="global-nav-link" data-tour="nav-ideas" :class="{ 'global-nav-link--active': route.path === '/ideas' }">Ideenkiste</router-link>
          <router-link v-if="showVorlagen" to="/templates" class="global-nav-link" data-tour="nav-templates" :class="{ 'global-nav-link--active': route.path === '/templates' }">Vorlagen</router-link>
          <router-link v-if="showAdmin" to="/admin" class="global-nav-link" :class="{ 'global-nav-link--active': route.path === '/admin' }">Admin</router-link>
        </div>
        <div class="global-nav-right">
          <span v-if="user" class="nav-connection" data-tour="nav-status" :class="isOnline ? 'nav-connection--online' : 'nav-connection--offline'">
            {{ isOnline ? 'Online' : 'Offline' }}
          </span>
          <HelpMenu />
          <UserAvatar data-tour="nav-avatar" />
        </div>
      </div>
    </nav>

    <!-- Mobile drawer menu -->
    <div
      v-if="user && mobileMenuOpen"
      class="mobile-nav-backdrop"
      @click="mobileMenuOpen = false"
    />
    <aside
      v-if="user"
      class="mobile-nav-drawer"
      :class="{ 'mobile-nav-drawer--open': mobileMenuOpen }"
    >
      <router-link v-if="inCamp" to="/camp" class="mobile-nav-link" :class="{ 'mobile-nav-link--active': route.path === '/camp' }" @click="mobileMenuOpen = false">Meine Lager</router-link>
      <template v-else>
      <router-link to="/" class="mobile-nav-link" :class="{ 'mobile-nav-link--active': route.path === '/' || route.path.startsWith('/activities') }" @click="mobileMenuOpen = false">Aktivitäten</router-link>
      <router-link to="/stats" class="mobile-nav-link" :class="{ 'mobile-nav-link--active': route.path === '/stats' }" @click="mobileMenuOpen = false">Statistik</router-link>
      <router-link v-if="showIdeenkiste" to="/ideas" class="mobile-nav-link" :class="{ 'mobile-nav-link--active': route.path === '/ideas' }" @click="mobileMenuOpen = false">Ideenkiste</router-link>
      <router-link v-if="showVorlagen" to="/templates" class="mobile-nav-link" :class="{ 'mobile-nav-link--active': route.path === '/templates' }" @click="mobileMenuOpen = false">Vorlagen</router-link>
      <router-link v-if="showAdmin" to="/admin" class="mobile-nav-link" :class="{ 'mobile-nav-link--active': route.path === '/admin' }" @click="mobileMenuOpen = false">Admin</router-link>
      </template>
    </aside>

    <!-- Auth loading splash -->
    <div v-if="authLoading" class="auth-loading">
      <div class="auth-loading-spinner" />
    </div>

    <!-- Login required overlay -->
    <div v-else-if="!user" class="auth-overlay">
      <div class="auth-box">
        <h1 class="auth-title">DPWeb</h1>
        <p class="auth-subtitle">Melde dich mit deinem Microsoft-Konto an.</p>
        <button class="auth-btn" @click="handleLogin" :disabled="loggingIn || setupLoading">
          <svg class="auth-ms-icon" viewBox="0 0 21 21" width="21" height="21">
            <rect x="0" y="0" width="10" height="10" fill="#f25022"/>
            <rect x="11" y="0" width="10" height="10" fill="#7fba00"/>
            <rect x="0" y="11" width="10" height="10" fill="#00a4ef"/>
            <rect x="11" y="11" width="10" height="10" fill="#ffb900"/>
          </svg>
          {{ loggingIn ? 'Anmelden...' : 'Mit Microsoft anmelden' }}
        </button>

        <!-- Debug login -->
        <template v-if="isDebug">
          <div class="auth-divider"><span>Debug Login</span></div>
          <select
            v-model="debugSelectedUser"
            class="auth-debug-select"
          >
            <option value="" disabled>Benutzer wählen…</option>
            <option v-for="u in debugUsers" :key="u.id" :value="u.id">
              {{ u.display_name }} ({{ u.role }}{{ u.department ? `, ${u.department}` : '' }})
            </option>
          </select>
          <button
            class="auth-btn auth-btn-debug"
            @click="handleDebugLogin"
            :disabled="!debugSelectedUser || loggingIn"
          >
            {{ loggingIn ? 'Anmelden...' : 'Als Benutzer anmelden' }}
          </button>
        </template>

        <p v-if="loginError" class="auth-error">{{ loginError }}</p>
      </div>
      <nav class="auth-legal-links" aria-label="Rechtliche Informationen">
        <router-link to="/impressum">Impressum</router-link>
        <router-link to="/datenschutz">Datenschutzerklärung</router-link>
      </nav>
    </div>

    <!-- App content -->
    <div v-else class="app" :class="{ 'app--force-drawer-stats': statsDisplayMode === 'always-drawer', 'app--wide': isWideLayout }">
      <MaintenanceBanner />
      <router-view />
      <BugReportButton v-if="config.GITHUB_BUG_REPORT_ENABLED" />
      <!-- Loaded on demand: no tour code is fetched while no tour is pending or running. -->
      <OnboardingTour v-if="onboardingUiNeeded" />
    </div>
    </template>
  </div>

</template>

<script setup lang="ts">
import { ref, computed, onMounted, onUnmounted, watch, defineAsyncComponent } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import UserAvatar from './components/UserAvatar.vue'
import HelpMenu from './components/HelpMenu.vue'
import AppSwitcher from './components/AppSwitcher.vue'
import { isCampPath } from './utils/campRoutes'
import BugReportButton from './components/BugReportButton.vue'
import MaintenanceBanner from './components/MaintenanceBanner.vue'
import { user, authLoading, loginError, initAuth, login, isDebug, debugLogin } from './composables/useAuth'
import { usePermissions } from './composables/usePermissions'
import { useOnboarding } from './composables/useOnboarding'
import { statsDisplayMode } from './composables/useUserPrefs'
import { useMidataCounts } from './composables/useMidataCounts'
import { useWebSocket, wsDisconnect, wsRegister } from './composables/useWebSocket'
import { useApiConnectionStatus } from './composables/useApi'
import { config, applyFeatureFlags } from './config'
import { isFeatureEnabled } from './composables/useFeatures'
import { ensureSetupStatus, setupLoading } from './composables/useSetupAuthConfig'
import {
  applyMaintenanceStatus,
  fetchMaintenanceStatus,
  maintenanceActive,
  startMaintenancePoll,
  stopMaintenancePoll,
} from './composables/useMaintenance'

const route = useRoute()
const router = useRouter()
const OnboardingTour = defineAsyncComponent(() => import('./components/OnboardingTour.vue'))
const { onboardingUiNeeded } = useOnboarding()
const inCamp = computed(() => isCampPath(route.path))
// Admin tables (users, import preview, logs) and the camp program use the full width of large screens.
const isWideLayout = computed(() => route.path === '/admin' || (isCampPath(route.path) && route.path !== '/camp'))
const { myPermissions, fetchMyPermissions, resetMyPermissions } = usePermissions()
const { startMidataAutoRefresh, stopMidataAutoRefresh, resetMidataCounts } = useMidataCounts()
const { connected } = useWebSocket((event) => {
  if (event.event === 'features_updated') {
    applyFeatureFlags(event.features)
    // The camp planning was switched off while someone is in it.
    if (inCamp.value && !isFeatureEnabled('camp')) void router.replace('/')
    return
  }
  if (event.event !== 'maintenance_status') return
  applyMaintenanceStatus({
    active: event.active,
    message: event.message,
    scheduled_start: event.scheduled_start,
    scheduled_end: event.scheduled_end,
  })
})
const { apiOnline } = useApiConnectionStatus()
const isOnline = computed(() => connected.value && apiOnline.value)
const isAdmin = computed(() => user.value?.role === 'admin')

let maintenanceRedirectInProgress = false

async function flushPendingChangesBeforeMaintenanceRedirect() {
  if (typeof window === 'undefined') return

  const pendingTasks: Promise<unknown>[] = []
  window.dispatchEvent(new CustomEvent<{ waitUntil: (promise: Promise<unknown>) => void }>(
    'dpw:before-maintenance-redirect',
    {
      detail: {
        waitUntil: (promise: Promise<unknown>) => {
          pendingTasks.push(Promise.resolve(promise).catch(() => undefined))
        },
      },
    },
  ))

  if (pendingTasks.length === 0) return

  await Promise.race([
    Promise.allSettled(pendingTasks),
    new Promise((resolve) => setTimeout(resolve, 1500)),
  ])
}

async function redirectToMaintenanceIfNeeded() {
  if (!maintenanceActive.value) return
  if (!user.value) return
  if (isAdmin.value) return
  if (route.path === '/maintenance') return
  if (maintenanceRedirectInProgress) return

  maintenanceRedirectInProgress = true

  await flushPendingChangesBeforeMaintenanceRedirect()

  maintenanceRedirectInProgress = false

  if (!maintenanceActive.value) return
  if (!user.value) return
  if (isAdmin.value) return
  if (route.path === '/maintenance') return

  window.location.replace('/maintenance')
}

const showVorlagen = computed(() =>
  (isFeatureEnabled('mail') && myPermissions.value?.mail_templates_scope && myPermissions.value.mail_templates_scope !== 'none') ||
  (isFeatureEnabled('forms') && myPermissions.value?.form_templates_scope && myPermissions.value.form_templates_scope !== 'none')
)
const showIdeenkiste = computed(() =>
  isFeatureEnabled('idea_box') && myPermissions.value?.ideenkiste_scope && myPermissions.value.ideenkiste_scope !== 'none'
)
const isPublicRoute = computed(() => !!route.meta?.public)
const isSetupRoute = computed(() => route.path === '/setup')
const showAdmin = computed(() => {
  const p = myPermissions.value
  if (!p) return false
  return (p.user_dept_scope && p.user_dept_scope !== 'none') ||
         (p.user_role_scope && p.user_role_scope !== 'none') ||
         (p.locations_manage_scope && p.locations_manage_scope !== 'none') ||
         (p.materials_manage_scope && p.materials_manage_scope !== 'none')
})

const loggingIn = ref(false)
const mobileMenuOpen = ref(false)
let maintenanceRedirectTimer: ReturnType<typeof setInterval> | null = null
watch(() => route.path, () => { mobileMenuOpen.value = false })
const debugSelectedUser = ref('')
const debugUsers = ref<{ id: string; display_name: string; role: string; department: string | null }[]>([])

async function fetchDebugUsers() {
  try {
    const res = await fetch('/api/debug/users')
    if (res.ok) debugUsers.value = await res.json()
  } catch { /* non-critical */ }
}

async function handleLogin() {
  loggingIn.value = true
  try { await login() } catch { /* loginError is displayed above. */ } finally { loggingIn.value = false }
}

async function handleDebugLogin() {
  if (!debugSelectedUser.value) return
  loggingIn.value = true
  try { await debugLogin(debugSelectedUser.value) } catch { /* loginError is displayed above. */ } finally { loggingIn.value = false }
}

async function enforceMaintenanceRedirect() {
  if (!user.value) return
  if (isAdmin.value) return
  await fetchMaintenanceStatus()
  await redirectToMaintenanceIfNeeded()
}

onMounted(() => {
  void (async () => {
    const needsSetup = await ensureSetupStatus()
    if (needsSetup) authLoading.value = false
    else await initAuth()
  })()
  if (isDebug) fetchDebugUsers()
  startMaintenancePoll(30_000)
  maintenanceRedirectTimer = setInterval(() => {
    void enforceMaintenanceRedirect()
  }, 10_000)
  void enforceMaintenanceRedirect()
})

onUnmounted(() => {
  stopMidataAutoRefresh()
  stopMaintenancePoll()
  if (maintenanceRedirectTimer) {
    clearInterval(maintenanceRedirectTimer)
    maintenanceRedirectTimer = null
  }
})

watch(user, (u) => {
  resetMyPermissions()
  if (u) {
    wsRegister(u.display_name, u.microsoft_oid)
    fetchMyPermissions().catch(() => {})
    if (config.MIDATA_ENABLED) {
      startMidataAutoRefresh(config.MIDATA_WEATHER_REFRESH_INTERVAL, 5000)
    } else {
      stopMidataAutoRefresh()
      resetMidataCounts()
    }
  } else {
    wsDisconnect()
    stopMidataAutoRefresh()
    resetMidataCounts()
  }
}, { immediate: true })

watch(() => config.MIDATA_ENABLED, (enabled) => {
  if (!user.value) return
  if (!enabled) {
    stopMidataAutoRefresh()
    resetMidataCounts()
    return
  }
  startMidataAutoRefresh(config.MIDATA_WEATHER_REFRESH_INTERVAL, 5000)
})

watch(() => config.MIDATA_WEATHER_REFRESH_INTERVAL, (interval) => {
  if (!user.value || !config.MIDATA_ENABLED) return
  stopMidataAutoRefresh()
  startMidataAutoRefresh(interval, 5000)
})

watch(
  () => [maintenanceActive.value, isAdmin.value, authLoading.value, route.path],
  () => {
    void redirectToMaintenanceIfNeeded()
  },
  { immediate: true },
)
</script>

<style scoped>
.auth-loading {
  display: flex;
  align-items: center;
  justify-content: center;
  min-height: calc(100vh - 56px);
}
.auth-loading-spinner {
  width: 36px;
  height: 36px;
  border: 3px solid var(--border);
  border-top-color: var(--accent);
  border-radius: 50%;
  animation: spin 0.7s linear infinite;
}
@keyframes spin { to { transform: rotate(360deg); } }

.auth-overlay {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  min-height: calc(100vh - 56px);
  padding: 24px;
}
.auth-box {
  background: var(--card-bg);
  border-radius: 16px;
  box-shadow: 0 4px 32px rgba(0,0,0,0.1);
  padding: 48px 40px;
  max-width: 380px;
  width: 100%;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 12px;
  text-align: center;
}
.auth-legal-links {
  display: flex;
  flex-wrap: wrap;
  justify-content: center;
  gap: 8px 20px;
}
.auth-legal-links {
  margin-top: 16px;
}
.auth-legal-links a {
  color: var(--text-muted);
  font-size: 0.85rem;
  text-underline-offset: 0.16em;
}
.auth-legal-links a:focus-visible {
  outline: 2px solid var(--text-primary);
  outline-offset: 3px;
  border-radius: 2px;
}
.auth-logo {
  width: 56px;
  height: 56px;
  margin-bottom: 4px;
}
.auth-title {
  font-size: 1.6rem;
  font-weight: 800;
  color: var(--text-primary);
  margin: 0;
}
.auth-subtitle {
  font-size: 0.95rem;
  color: var(--text-muted);
  margin: 0 0 8px;
}
.auth-btn {
  display: flex;
  align-items: center;
  gap: 12px;
  padding: 12px 24px;
  background: var(--btn-primary-bg);
  color: #fff;
  border: none;
  border-radius: 8px;
  font-size: 0.95rem;
  font-weight: 600;
  cursor: pointer;
  width: 100%;
  justify-content: center;
  transition: background 0.15s;
  margin-top: 4px;
}
.auth-btn:hover:not(:disabled) { background: var(--btn-primary-bg-hover); }
.auth-btn:disabled { opacity: 0.6; cursor: default; }
.auth-ms-icon { flex-shrink: 0; }
.auth-error {
  margin: 4px 0 0;
  font-size: 0.85rem;
  color: var(--error-color);
  text-align: center;
}

.auth-divider {
  width: 100%;
  display: flex;
  align-items: center;
  gap: 12px;
  margin: 8px 0 0;
  color: var(--text-subtle);
  font-size: 0.82rem;
}
.auth-divider::before,
.auth-divider::after {
  content: '';
  flex: 1;
  height: 1px;
  background: var(--border);
}
.auth-debug-select {
  width: 100%;
  padding: 10px 12px;
  border: 1px solid var(--input-border);
  border-radius: 8px;
  font-size: 0.9rem;
  background: var(--input-bg);
  color: var(--input-color);
  cursor: pointer;
  appearance: none;
  background-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='12' viewBox='0 0 12 12'%3E%3Cpath fill='%236b7280' d='M6 8L1 3h10z'/%3E%3C/svg%3E");
  background-repeat: no-repeat;
  background-position: right 12px center;
  padding-right: 32px;
}
.auth-btn-debug {
  background: var(--text-muted);
}
.auth-btn-debug:hover:not(:disabled) { background: #4b5563; }
.auth-debug-loading {
  font-size: 0.85rem;
  color: var(--text-subtle);
}

.global-nav-links {
  display: flex;
  align-items: center;
  gap: 4px;
  margin-left: 24px;
}

.global-nav-link {
  padding: 6px 14px;
  font-size: 0.88rem;
  font-weight: 600;
  color: var(--text-muted);
  text-decoration: none;
  border-radius: 6px;
  transition: color 0.15s, background 0.15s;
}
.global-nav-link:hover {
  color: var(--accent);
  background: var(--nav-link-active-bg);
}
.global-nav-link--active {
  color: var(--accent);
  background: var(--nav-link-active-bg);
}

.global-nav-right {
  margin-left: auto;
  display: flex;
  align-items: center;
  gap: 12px;
}

.nav-connection {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  min-width: 78px;
  padding: 4px 10px;
  border-radius: 999px;
  font-size: 0.78rem;
  font-weight: 700;
  line-height: 1;
  border: 1px solid transparent;
}

.nav-connection--online {
  color: var(--success-color);
  background: var(--success-bg);
  border-color: var(--success-color);
}

.nav-connection--offline {
  color: var(--error-color);
  background: var(--error-bg);
  border-color: var(--error-border);
}

/* Burger button — hidden by default, shown on small screens */
.global-nav-burger {
  display: none;
  flex-direction: column;
  justify-content: center;
  gap: 4px;
  width: 40px;
  height: 40px;
  padding: 8px;
  margin-right: 4px;
  background: transparent;
  border: none;
  border-radius: 8px;
  cursor: pointer;
  transition: background 0.15s;
}
.global-nav-burger:hover {
  background: var(--bg-hover);
}
.burger-line {
  display: block;
  width: 22px;
  height: 2px;
  background: var(--text-secondary);
  border-radius: 2px;
  transition: transform 0.2s, opacity 0.2s;
  transform-origin: center;
}
.global-nav-burger--open .burger-line:nth-child(1) {
  transform: translateY(6px) rotate(45deg);
}
.global-nav-burger--open .burger-line:nth-child(2) {
  opacity: 0;
}
.global-nav-burger--open .burger-line:nth-child(3) {
  transform: translateY(-6px) rotate(-45deg);
}

/* Mobile drawer */
.mobile-nav-backdrop {
  position: fixed;
  inset: 60px 0 0 0;
  background: rgba(15, 23, 42, 0.35);
  z-index: 98;
  animation: fadeIn 0.2s ease;
}
@keyframes fadeIn { from { opacity: 0; } to { opacity: 1; } }

.mobile-nav-drawer {
  position: fixed;
  top: 60px;
  left: 0;
  width: min(280px, 80vw);
  height: calc(100vh - 60px);
  background: var(--bg-surface);
  border-right: 1px solid var(--border);
  box-shadow: 2px 0 12px rgba(0, 0, 0, 0.08);
  z-index: 99;
  padding: 16px 12px;
  display: flex;
  flex-direction: column;
  gap: 4px;
  transform: translateX(-100%);
  transition: transform 0.25s ease;
  visibility: hidden;
}
.mobile-nav-drawer--open {
  transform: translateX(0);
  visibility: visible;
}
.mobile-nav-link {
  display: block;
  padding: 12px 14px;
  font-size: 1rem;
  font-weight: 600;
  color: var(--text-secondary);
  text-decoration: none;
  border-radius: 8px;
  transition: background 0.15s, color 0.15s;
}
.mobile-nav-link:hover {
  background: var(--nav-link-active-bg);
  color: var(--accent);
}
.mobile-nav-link--active {
  color: var(--accent);
  background: var(--nav-link-active-bg);
}

@media (max-width: 767px) {
  .global-nav-burger {
    display: flex;
  }
  .global-nav-links {
    display: none;
  }
}

@media (max-width: 599px) {
  .global-nav-title {
    display: none;
  }
  .nav-connection {
    display: none;
  }
  .global-nav-inner {
    padding: 0 12px;
  }
}

.maintenance-overlay {
  position: fixed;
  inset: 0;
  z-index: 200;
  display: flex;
  align-items: center;
  justify-content: center;
  background: var(--bg, #f8fafc);
  padding: 24px;
}
.maintenance-box {
  background: var(--card-bg, #fff);
  border-radius: 16px;
  box-shadow: 0 4px 32px rgba(0,0,0,0.12);
  padding: 48px 40px;
  max-width: 420px;
  width: 100%;
  text-align: center;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 12px;
}
.maintenance-icon { font-size: 3rem; line-height: 1; }
.maintenance-title {
  font-size: 1.6rem;
  font-weight: 800;
  color: var(--text-primary);
  margin: 0;
}
.maintenance-message {
  font-size: 1rem;
  color: var(--text-secondary);
  margin: 0;
}
.maintenance-end {
  font-size: 0.9rem;
  color: var(--text-muted);
  margin: 0;
}
.maintenance-hint {
  font-size: 0.82rem;
  color: var(--text-subtle, var(--text-muted));
  margin: 4px 0 0;
}
</style>
