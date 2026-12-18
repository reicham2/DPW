/**
 * DPWeb and the camp planning («Lager») share one frontend build and one host.
 * The camp planning lives under /camp; a separate subdomain may follow later.
 */

export const CAMP_BASE_PATH = '/camp';

/** True for routes that belong to the camp planning. */
export function isCampPath(path: string): boolean {
	return path === CAMP_BASE_PATH || path.startsWith(`${CAMP_BASE_PATH}/`);
}
