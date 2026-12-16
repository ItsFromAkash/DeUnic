import type { FilePickerRepository } from '@/domain/repositories'
import { PickedItemEntity } from '@/domain/entities'
import { pickNativeFiles, pickNativeFolder } from '@/data/bridge/nativeBridge'

export class FilePickerRepositoryImpl implements FilePickerRepository {
  async pickFiles(): Promise<PickedItemEntity[]> {
    const items = await pickNativeFiles()
    return items.map((item) => PickedItemEntity.fromPickedItem(item))
  }

  async pickFolder(): Promise<PickedItemEntity[]> {
    const items = await pickNativeFolder()
    return items.map((item) => PickedItemEntity.fromPickedItem(item))
  }
}