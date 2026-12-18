/**
 * DPWeb and the camp planning share one frontend build. The camp planning is
 * served on the `camp.` subdomain of the DPWeb host (e.g. camp.dpw.example.ch);
 * where no subdomain is possible (localhost, IP addresses) it lives under /camp.
 */

export const CAMP_SUBDOMAIN = 'camp.';
export const CAMP_BASE_PATH = '/camp';

export function isCampHost(hostname: string): boolean {
	return hostname.toLowerCase().startsWith(CAMP_SUBDOMAIN);
}

function supportsSubdomain(hostname: string): boolean {
	if (!hostname.includes('.')) return false; // localhost
	if (/^\d{1,3}(\.\d{1,3}){3}$/.test(hostname)) return false; // IPv4
	if (hostname.includes(':') || hostname.startsWith('[')) return false; // IPv6
	return true;
}

export interface AppTargets {
	/** URL of the DPWeb activity planning start page. */
	dpw: string;
	/** URL of the camp planning start page. */
	camp: string;
}

/** Where the app switcher leads, computed from the current location. */
export function appTargets(loc: Pick<Location, 'protocol' | 'hostname' | 'port'>): AppTargets {
	const port = loc.port ? `:${loc.port}` : '';
	const host = loc.hostname;
	if (isCampHost(host)) {
		const dpwHost = host.slice(CAMP_SUBDOMAIN.length);
		return { dpw: `${loc.protocol}//${dpwHost}${port}/`, camp: CAMP_BASE_PATH };
	}
	if (!supportsSubdomain(host)) return { dpw: '/', camp: CAMP_BASE_PATH };
	return { dpw: '/', camp: `${loc.protocol}//${CAMP_SUBDOMAIN}${host}${port}${CAMP_BASE_PATH}` };
}

/** True for routes that belong to the camp planning. */
export function isCampPath(path: string): boolean {
	return path === CAMP_BASE_PATH || path.startsWith(`${CAMP_BASE_PATH}/`);
}
