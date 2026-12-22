import { ref } from 'vue';
import type { CampPost, CampPostBlock, CampPostKind } from '../types';
import { useCamps } from './useCamps';
import { postImageIds } from '../utils/campPostText';

/** An image in a Lagerdraht editor: already stored (id) or picked (file + preview url). */
export interface CampEditImage {
	key: number;
	id?: string;
	file?: File;
	url?: string;
	name: string;
}

let nextKey = 1;
export const campEditKey = () => nextKey++;

/** Editor images for stored image ids, with their file names. */
export function campEditImages(post: CampPost | undefined, ids: string[]): CampEditImage[] {
	return ids.map((id) => ({ key: campEditKey(), id, name: post?.images.find((i) => i.id === id)?.filename ?? 'Bild' }));
}

export function releaseEditImages(images: CampEditImage[]) {
	for (const img of images) if (img.url) URL.revokeObjectURL(img.url);
}

/**
 * Saves a Lagerdraht or Instagram post with its images: creates the post if
 * needed, uploads new images, stores the blocks with the final image ids and
 * deletes images that are no longer used.
 */
export function useCampPostSave() {
	const { createResource, updateResource, uploadPostImage, deletePostImage } = useCamps();
	const progress = ref('');

	async function save(opts: {
		post?: CampPost;
		kind: CampPostKind;
		periodId: string;
		dayOffset: number;
		title: string;
		images: CampEditImage[];
		/** Lagerdraht preview image (also uploaded, kept outside the galleries). */
		cover?: CampEditImage | null;
		blocks: (imageId: (img: CampEditImage) => string | undefined) => CampPostBlock[];
	}): Promise<string> {
		const uploaded = new Map<number, string>();
		const idOf = (img: CampEditImage) => img.id ?? uploaded.get(img.key);
		// 1. The post must exist before its images can be uploaded.
		let postId = opts.post?.id;
		if (!postId) {
			const created = await createResource<CampPost>('posts', {
				kind: opts.kind,
				period_id: opts.periodId,
				day_offset: opts.dayOffset,
				title: opts.title,
				blocks: opts.blocks(idOf),
			});
			postId = created.id;
		}
		// 2. Upload new images.
		const all = opts.cover ? [...opts.images, opts.cover] : opts.images;
		const pending = all.filter((img) => img.file && !img.id);
		try {
			for (const [n, img] of pending.entries()) {
				progress.value = `Bild ${n + 1} von ${pending.length}…`;
				const res = await uploadPostImage(postId, img.file!);
				uploaded.set(img.key, res.id);
			}
		} finally {
			progress.value = '';
		}
		// 3. Store title and content with the final image ids.
		const blocks = opts.blocks(idOf);
		const patch: Record<string, unknown> = { title: opts.title, blocks };
		const coverId = opts.cover ? idOf(opts.cover) ?? null : null;
		if (opts.kind === 'draht') patch.cover_image_id = coverId;
		await updateResource('posts', postId, patch);
		// 4. Remove images that are no longer part of the post.
		const keep = new Set(postImageIds(blocks));
		if (coverId) keep.add(coverId);
		for (const img of opts.post?.images ?? []) if (!keep.has(img.id)) await deletePostImage(img.id);
		return postId;
	}

	return { save, progress };
}
