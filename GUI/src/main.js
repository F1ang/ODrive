import Vue from 'vue'
import App from './App.vue'
import store from './store'
import Tooltip from 'vue-directive-tooltip';
import 'vue-directive-tooltip/dist/vueDirectiveTooltip.css';
import 'typeface-roboto/index.css';

Vue.config.productionTip = false
Vue.use(Tooltip);

new Vue({
  store,
  // 渲染，h 表示初值为 > h(App)
  render: h => h(App)
}).$mount('#app')
