import type { GalleryRepository } from '@/domain/repositories'
import { GalleryFile } from '@/domain/entities'
import {
  listGalleryFiles,
  saveGalleryFiles,
  deleteGalleryFiles,
  readGalleryText,
  galleryPreviewUrl,
  type GallerySaveResult,
  type GalleryDeleteResult,
} from '@/data/bridge/nativeBridge'

export class GalleryRepositoryImpl implements GalleryRepository {
  async listFiles(): Promise<GalleryFile[]> {
    const files = await listGalleryFiles()
    return files.map(GalleryFile.fromGalleryFileInfo)
  }

  async saveFiles(paths: string[]): Promise<GallerySaveResult[]> {
    return saveGalleryFiles(paths)
  }

  async deleteFiles(paths: string[]): Promise<GalleryDeleteResult[]> {
    return deleteGalleryFiles(paths)
  }

  async readText(path: string): Promise<{ text: string; truncated: boolean }> {
    return readGalleryText(path)
  }

  getPreviewUrl(path: string): string {
    return galleryPreviewUrl(path)
  }
}