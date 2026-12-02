import { defineStore } from 'pinia'
import i18n from '@/i18n'
import settings from '@/api/settings'

const { t, availableLocales } = i18n.global

export const useSettingsStore = defineStore('SettingsStore', {
  actions: {
    currentAppearance() {
      return this.$state.appearance
    },
    currentLocale() {
      const languages = availableLocales
      let locale = languages.find((lang) => lang === i18n.global.locale.value)
      const [partial] = i18n.global.locale.value.split('-')
      if (!locale) {
        locale = languages.find((lang) => lang === partial)
      }
      if (!locale) {
        locale = languages.find((lang) => lang.split('-')[0] === partial)
      }
      if (!locale) {
        locale = i18n.global.fallbackLocale
      }
      return locale
    },
    get(categoryName, optionName) {
      const option =
        this.categories
          .find((c) => c.name === categoryName)
          ?.options.find((o) => o.name === optionName) ?? {}
      return {
        category: categoryName,
        name: optionName,
        value: option.value,
        ...option
      }
    },
    async initialise() {
      this.$state = await settings.state()
    },
    setAppearance(appearance) {
      this.$state.appearance = appearance
      const element = document.documentElement
      if (appearance === 'auto') {
        element.removeAttribute('data-theme')
      } else {
        element.setAttribute('data-theme', appearance)
      }
    },
    setLocale(locale) {
      i18n.global.locale.value = locale
    },
    settings(categoryName, group) {
      return (
        this.categories.find((category) => category.name === categoryName)
          ?.options ?? []
      )
        .filter((setting) => setting.name.startsWith(group))
        .map((setting) => ({
          ...setting,
          category: categoryName
        }))
    },
    update(option) {
      const settingCategory = this.categories.find(
        (category) => category.name === option.category
      )
      if (!settingCategory) {
        return
      }
      const settingOption = settingCategory.options.find(
        (setting) => setting.name === option.name
      )
      if (settingOption) {
        settingOption.value = option.value
      }
    }
  },
  getters: {
    appearances() {
      return [
        { id: 'auto', name: t('settings.appearance.auto') },
        { id: 'light', name: t('settings.appearance.light') },
        { id: 'dark', name: t('settings.appearance.dark') }
      ]
    },
    locales() {
      return availableLocales.map((item) => ({
        id: item,
        name: t(`language.${item}`)
      }))
    },
    showFilepathNowPlaying: (state) =>
      state.get('webinterface', 'show_filepath_now_playing')?.value ?? false
  },
  state: () => ({ appearance: 'auto', categories: [] })
})
