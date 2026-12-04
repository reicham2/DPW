<template>
	<div class="public-page">
		<PublicPageHeader :label="label" />
		<main class="public-page-content">
			<slot />
		</main>
		<footer class="public-page-footer">
			<nav aria-label="Rechtliche Informationen">
				<router-link to="/impressum">Impressum</router-link>
				<router-link to="/datenschutz">Datenschutzerklärung</router-link>
			</nav>
		</footer>
	</div>
</template>

<script setup lang="ts">
import PublicPageHeader from './PublicPageHeader.vue';

defineProps<{ label: string }>();
</script>

<style scoped>
.public-page {
	min-height: 100vh;
	background: var(--bg-base);
	color: var(--text-primary);
	line-height: 1.6;
}

.public-page-content {
	max-width: 860px;
	margin: 0 auto;
	padding: 32px 24px;
}

.public-page-footer {
	border-top: 1px solid var(--nav-border);
}

.public-page-footer nav {
	max-width: 860px;
	margin: 0 auto;
	padding: 16px 24px;
	display: flex;
	flex-wrap: wrap;
	justify-content: center;
	gap: 8px 24px;
}

.public-page-footer a {
	color: var(--text-secondary);
	font-size: 0.9rem;
	text-underline-offset: 0.16em;
}

.public-page-footer a:focus-visible {
	outline: 2px solid var(--text-primary);
	outline-offset: 3px;
	border-radius: 2px;
}

.public-page-content :deep(.loading-state),
.public-page-content :deep(.error-state),
.public-page-content :deep(.success-state) {
	display: flex;
	flex-direction: column;
	align-items: center;
	gap: 12px;
	padding: 48px 24px;
	background: var(--card-bg);
	border: 1px solid var(--card-border);
	border-radius: 16px;
	color: var(--text-primary);
	text-align: center;
}

@media (max-width: 599px) {
	.public-page-content {
		padding: 20px 16px;
	}

	.public-page-footer nav {
		padding: 14px 16px;
	}
}
</style>
