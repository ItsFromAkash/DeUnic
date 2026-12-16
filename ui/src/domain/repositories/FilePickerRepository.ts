import { PickedItemEntity } from '../entities'

export interface FilePickerRepository {
  pickFiles(): Promise<PickedItemEntity[]>
  pickFolder(): Promise<PickedItemEntity[]>
}