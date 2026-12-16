import { GalleryFile } from '../entities'

export interface GalleryRepository {
  listFiles(): Promise<GalleryFile[]>
  saveFiles(paths: string[]): Promise<Array<{ path: string; status: 'saved' | 'exists' | 'error'; message: string }>>
  deleteFiles(paths: string[]): Promise<Array<{ path: string; success: boolean; message: string }>>
  readText(path: string): Promise<{ text: string; truncated: boolean }>
  getPreviewUrl(path: string): string
}