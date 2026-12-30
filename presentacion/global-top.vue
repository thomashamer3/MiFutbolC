<template>
  <div v-if="$nav.currentLayout !== 'cancha'" class="avance">
    <div class="avance-linea">
      <span class="avance-pelota" :style="{ left: `${(($nav.currentPage - 1) / ($nav.total - 1)) * 100}%` }" />
    </div>
    <span class="avance-numero">{{ $nav.currentPage }} / {{ $nav.total }}</span>
  </div>
</template>
